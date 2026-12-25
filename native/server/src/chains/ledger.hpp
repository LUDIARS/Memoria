// Domain: service-runtime
#pragma once
//ステートフルプロセスチェーンの台帳。画面が頼んだ長い仕事の、進み具合と結果を持つ (spec/interface/common.md「チェーン」)
//  中身 (desk.hpp) を触るのは台帳の 1 本の糸だけにし、要求の糸・仕事の糸・イベントループは、頼みを渡すだけにする
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <portus/chain_json.hpp>
#include <portus/log.hpp>
#include <portus/ws.hpp>

#include "chains/desk.hpp"
#include "chains/operation.hpp"
#include "chains/record_store.hpp"
#include "chains/work.hpp"
#include "jobs/background_threads.hpp"

namespace memoria::server::chains {

//仕事 (Work) が終わりを知らせてくるので、仕事を持つ列より後に破棄する
//Thread-safety: thread-safe。start・request_stop・join は、組み立てと終わりのスレッドだけが呼ぶ
class Ledger {
public:
	Ledger(const std::filesystem::path& data_dir, portus::Logger log);
	~Ledger();
	Ledger(const Ledger&) = delete;
	Ledger& operator=(const Ledger&) = delete;

	//操作を宣言する。start の前に、全部を済ませる。番号か名前の重なりは std::logic_error
	void declare(const Operation& operation);
	//前に終わったときの記録を戻して、受付を始める
	void start();

	//今の口や時計からの仕事を載せる。いつでも新しく作り (相乗りしない)、チェーンはあとから見に来られる
	[[nodiscard]] WorkPtr open(const std::string& lane, const std::string& target);

	//待ち行列の無い仕事を、1 件に 1 本の糸で動かす。同時に動く数は、操作の max_running が抑える
	using Body = std::function<portus::Json(Step&)>;
	void run_in_background(const WorkPtr& work, Body body);
	//今の口が、この糸で動かして結果を待つとき。例外は body のもの
	[[nodiscard]] portus::Json run_here(const std::string& lane, const std::string& target, const Body& body);

	//チェーンを始めて、規定時間まで待った答えを返す。params は path の値も合わせたもの
	[[nodiscard]] portus::ChainHttpAnswer begin(const Operation& operation, const portus::ChainContext& context, const portus::Json& params, const Order& order);
	[[nodiscard]] portus::ChainHttpAnswer read(bool is_same_machine, const portus::ReadChainRequest& request);
	[[nodiscard]] portus::ChainHttpAnswer cancel(bool is_same_machine, const portus::CancelChainRequest& request);

	//root の操作で今動いている仕事を見るチェーン (desk.hpp の watch)。この端末だけの口のものは、ほかの端末には無いものとして答える
	[[nodiscard]] std::optional<portus::ChainKey> watch(bool is_same_machine, const std::string& root, const std::string& target);

	//画面の WebSocket を加える。on_message を使い、on_close には足す。イベントループから、受け取り始める前に呼ぶ
	void join_screen(const std::shared_ptr<portus::WebSocket>& socket, bool is_same_machine);

	//全部の仕事に、本体が終わる印を立てる。このあとの頼みは断る
	void request_stop();
	//run_in_background の仕事が終わるのを待ち、台帳の糸を止め、画面の接続を手放す。仕事の列を止めた後、イベントループより先に呼ぶ
	void join();

private:
	using Task = std::function<void(std::int64_t now_ms)>;

	struct NewWork {
		std::uint64_t id = 0;
		std::shared_ptr<WorkSignals> signals;
		WorkPtr work;
	};
	[[nodiscard]] NewWork make_work();
	void post(Task task);
	void run_all();
	void run_safely(const Task& task) const;
	//頼みを台帳の糸へ渡す
	[[nodiscard]] std::future<portus::ChainHttpAnswer> ask(std::function<void(HttpAnswer, std::int64_t now_ms)> request);

	const portus::Logger log_;
	RecordStore store_;
	Desk desk_;									//start の後は、台帳の糸だけが触る
	std::map<std::uint16_t, Operation> operations_;

	std::mutex mutex_;
	std::condition_variable has_task_;
	std::deque<Task> tasks_;
	std::vector<std::weak_ptr<WorkSignals>> signals_;	//本体が終わるときに立てる印
	std::uint64_t next_work_ = 1;
	std::uint64_t next_screen_ = 2;				//偶数。HTTP の番号 (connections.cpp) は奇数
	bool is_stopping_ = false;
	bool is_joining_ = false;
	std::thread thread_;
	jobs::BackgroundThreads background_;		//仕事が上のものを使うので、最後に置く
};

}
