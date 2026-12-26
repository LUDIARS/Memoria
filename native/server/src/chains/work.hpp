// Domain: service-runtime
#pragma once
//チェーンで進み具合を見せる仕事。仕事の側は Step へ単位を足しながら進め、誰が見ているかは知らない (見る側は ledger.hpp)
//  今の口や時計から頼まれた仕事も同じ形で動かすので、あとから来たチェーンが途中から見られる
#include <atomic>
#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <portus/chain_message.hpp>
#include <portus/json.hpp>

#include "runtime/stop.hpp"

namespace memoria::server::chains {

//単位の失敗。種類を選んで失敗させたいときに投げる。what() は記録のためのもので、封筒には入れない
class Failure : public std::runtime_error {
public:
	//kind は小文字と数字と '-'
	Failure(std::string kind, bool is_retryable, const std::string& message, portus::UnitEffect effect = portus::UnitEffect::none)
		: std::runtime_error(message), problem_{ std::move(kind), is_retryable, std::nullopt }, effect_(effect) {}

	[[nodiscard]] const portus::ChainProblem& problem() const { return problem_; }
	[[nodiscard]] portus::UnitEffect effect() const { return effect_; }

private:
	portus::ChainProblem problem_;
	portus::UnitEffect effect_;
};

//単位 1 つの宣言
struct Part {
	std::string name;						//小文字と数字と '-'
	std::string key = {};					//並列の単位を見分ける対象。使えない文字が入っていれば、短い印に置き換える
	bool is_required = true;				//偽なら、失敗しても親は続けられる
	std::string failure = "failed";			//例外で終わったときの失敗の種類。やり直せるものとして知らせる
	std::string after = {};					//待つ兄弟の name。先に plan か run で足しておく
	portus::UnitEffect effect = portus::UnitEffect::none;	//うまく終わったときに残る副作用
};

//仕事の側で起きたこと。node は仕事の中の番号で、0 が根
struct WorkEvent {
	enum class Kind { added, started, result, finished, failed, cancelled };
	Kind kind = Kind::started;
	std::size_t node = 0;
	std::size_t parent = 0;					//added
	std::optional<std::size_t> after = {};	//added
	std::string name = {};					//added
	std::string key = {};					//added
	bool is_required = true;				//added
	portus::Json value = {};				//result の中身。根の finished では data
	portus::ChainProblem problem = {};		//failed
	portus::UnitEffect effect = portus::UnitEffect::none;	//finished・failed
};

class Work;

//単位 1 つの取っ手。Work::run の中だけで使う
//Thread-safety: thread-safe。同じ単位の下で、何本かの糸から run を呼んでよい
class Step {
public:
	Step(Work& work, std::size_t node) : work_(&work), node_(node) {}

	//まだ始めない単位を先に見せる。同じ name と key の run が来たら始まる。
	//前の段が失敗すれば skipped になり、呼ばれないままこの単位が終われば、することが無かったものとして終える
	void plan(const Part& part);

	//子の単位として fn(子) を動かし、その戻り値を返す。例外は子の失敗として知らせてから投げ直す
	template <std::invocable<Step&> F>
	auto run(const Part& part, F&& fn) {
		Step child = begin(part);
		return child.guard([&] {
			using Value = std::invoke_result_t<F, Step&>;
			if constexpr (std::is_void_v<Value>) {
				std::forward<F>(fn)(child);
				child.finish(part.effect);
			} else {
				Value value = std::forward<F>(fn)(child);
				child.finish(part.effect);
				return value;
			}
		}, part);
	}

	//任意の単位 (is_required は偽になる)。失敗しても投げずに、理由の文を返す。うまく終われば nullopt
	std::optional<std::string> attempt(Part part, const std::function<void(Step&)>& fn);

	//単位に分けて書いた仕事を、画面には単位を見せずに動かす (いくつもの対象を 1 つの単位にまとめるとき)。印は同じものを見る
	[[nodiscard]] portus::Json run_unseen(const std::function<portus::Json(Step&)>& body) const;

	//LLM と外の取得に渡す印と、取り消されたか。Work のものと同じ
	[[nodiscard]] runtime::StopFlag stop() const;
	[[nodiscard]] bool is_cancelled() const;
	[[nodiscard]] std::function<void()> stopper() const;

	//この単位の結果 (オブジェクト、小数は不可)。1 度だけ。子が動いている間でも先に届く
	void result(portus::Json value);

private:
	friend class Work;

	Step begin(const Part& part);
	void finish(portus::UnitEffect effect);
	void fail(const portus::ChainProblem& problem, portus::UnitEffect effect, bool is_required);
	void cancel();

	template <class F>
	auto guard(F&& body, const Part& part) -> std::invoke_result_t<F> {
		try {
			return body();
		} catch (const Failure& failure) {
			fail(failure.problem(), failure.effect(), part.is_required);
			throw;
		} catch (const std::exception&) {
			fail({ part.failure, true, std::nullopt }, portus::UnitEffect::none, part.is_required);
			throw;
		} catch (const runtime::Stopped&) {
			cancel();
			throw;
		}
	}

	Work* work_;
	std::size_t node_;
};

//台帳と仕事で分け合う印
struct WorkSignals {
	std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
	std::atomic<bool> is_cancelled = false;		//頼んだ人が取り消した。stop より先に立てる
};

//仕事 1 つ。作るのは台帳だけ
//Thread-safety: thread-compatible。run は 1 度だけ。ほかはどのスレッドから呼んでもよい
class Work {
public:
	//report は、動かしている糸 (何本かのことがある) から、起きた順に呼ばれる。on_dropped は、終わりを知らせないまま捨てられたとき
	struct Observer {
		std::function<void(WorkEvent)> report;
		std::function<void(const std::string& record)> on_record;
		std::function<void()> on_dropped;
	};

	Work(std::shared_ptr<WorkSignals> signals, Observer observer);
	~Work();
	Work(const Work&) = delete;
	Work& operator=(const Work&) = delete;

	//LLM と外の取得に渡す印。本体が終わるときと、取り消されたときに立つ
	[[nodiscard]] runtime::StopFlag stop() const { return signals_->stop; }
	//頼んだ人が取り消したのか。偽のまま Stopped で終わるのは、本体が終わるときか、stopper で止めたとき
	[[nodiscard]] bool is_cancelled() const { return signals_->is_cancelled; }
	//見ている人がいても、この仕事をやめさせる口 (今の取り消しの口と、作り直し)。仕事より長く持っていてよい。
	//止まった仕事の側は、理由を付けた Failure に替えて投げる (Stopped のままだと、見ている人には終わりが届かない)
	[[nodiscard]] std::function<void()> stopper() const {
		return [signals = signals_] { *signals->stop = true; };
	}

	//結果を書く行の番号。頼まれたときには決まっておらず、行を作ってから分かる仕事で知らせる。画面が探すときに使い、相乗りの相手は選ばない
	void writes_to(const std::string& record) { observer_.on_record(record); }

	//仕事の全体を動かす。body の戻り値が根の data。例外は根の失敗として知らせてから投げ直す。
	//始める前に取り消されていれば、body を呼ばずに Stopped を投げる
	void run(const std::function<portus::Json(Step&)>& body);

private:
	friend class Step;

	struct Node {
		std::string name;
		std::string key;
		std::size_t parent = 0;
		bool is_started = false;
		bool is_ended = false;
		bool has_failed_child = false;		//必須の子が失敗した。親の失敗は「子の失敗」になる
	};

	std::size_t add(std::size_t parent, const Part& part);		//鍵を持って呼ぶ
	void report(WorkEvent event);								//鍵を持って呼ぶ
	void run_unstarted_children(std::size_t parent);			//鍵を持って呼ぶ
	void fail_running_descendants(std::size_t ancestor);		//鍵を持って呼ぶ。止められた段が残っていると、親を終えられない

	const std::shared_ptr<WorkSignals> signals_;
	const Observer observer_;
	std::mutex mutex_;
	std::vector<Node> nodes_;
};

using WorkPtr = std::shared_ptr<Work>;

}
