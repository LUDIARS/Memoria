// Domain: task-management
#pragma once
//タスクの読み書き (server/tasks/actio.ts)。タスクを使うどの領域も、ここから読む。中身はすべて Actio にある
//  Actio の返事を待つので、DB の鍵を持ったまま呼ばない。設定が無い・届かない・返事の形が違うときは ActioFailure、停止は runtime::Stopped
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "tasks/actio_client.hpp"

namespace memoria::server::tasks {

struct ListOptions {
	std::optional<std::string> status = std::nullopt;	//"todo"・"doing"・"done"。無ければ全部
	std::string kind = "task";							//"task"・"goal"・"all"
	double limit = 100;									//NaN なら 1 つも返さない (JS の slice と同じ)
	double offset = 0;
};

inline constexpr double kNoLimit = std::numeric_limits<double>::infinity();

class ActioTasks {
public:
	//deadline は、待てる時間の決まった呼び手 (LINE の中継) が渡す
	ActioTasks(db::SharedDatabase& database, const EnvLookup& env, const runtime::StopFlag& stop, std::optional<WaitUntil> deadline = std::nullopt)
		: database_(database), env_(env), actio_(env, stop, deadline) {}

	//同じ相手を、deadline まで待つもの
	[[nodiscard]] ActioTasks until(WaitUntil deadline) const {
		ActioTasks hurried = *this;
		hurried.actio_ = actio_.until(deadline);
		return hurried;
	}

	//画面の順 (状態 → 期日 → 新しい順)。Actio の一覧を最後のページまで読む。途中で失敗したら、読めた分だけを返さずに例外にする
	[[nodiscard]] std::vector<portus::Json> list(const ListOptions& options) const;
	//まだ終わっていない普通のタスク。「これから」のあとに「進行中」、それぞれ limit 件まで
	[[nodiscard]] std::vector<portus::Json> unfinished(double limit) const;
	//無ければ null
	[[nodiscard]] portus::Json find(double id) const;

	//input は Actio へそのまま送る項目 (title・details・status…)。戻り値は、できたタスク。
	//同じ source_ref で送り直せば、Actio は前に作ったものを返す
	[[nodiscard]] portus::Json insert(const portus::Json& input) const;
	//Actio が持つ項目だけを送る。送るものが無ければ何もしない
	void update(double id, const portus::Json& patch) const;
	void remove(double id) const;

	[[nodiscard]] portus::Json categories() const;
	void add_category(const std::string& name) const;
	void remove_category(const std::string& name) const;

	//MEMORIA_TASK_BACKEND。C++ 版が使えるのは "actio" だけ
	[[nodiscard]] std::string backend_name() const { return env_("MEMORIA_TASK_BACKEND").value_or("actio"); }

private:
	[[nodiscard]] portus::Json ask(const std::string& path, const std::string& method = "GET", const std::optional<portus::Json>& body = std::nullopt) const;
	//知らない番号なら、全部を読み直してから探す
	[[nodiscard]] std::optional<std::string> resolve(double id) const;
	[[nodiscard]] std::string known_path(double id) const;
	[[nodiscard]] std::vector<portus::Json> read_pages(const std::string& path) const;

	db::SharedDatabase& database_;
	EnvLookup env_;
	ActioClient actio_;
};

}
