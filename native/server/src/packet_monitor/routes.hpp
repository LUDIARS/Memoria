// Domain: network-monitor
#pragma once
//通信の記録 (/api/packet-monitor/*)
#include <filesystem>
#include <mutex>
#include <string>

#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "chains/operation.hpp"
#include "config.hpp"
#include "http/route_table.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "packet_monitor/inspection.hpp"
#include "packet_monitor/process_traffic.hpp"
#include "packet_monitor/registered_endpoints.hpp"
#include "packet_monitor/reverse_names.hpp"
#include "packet_monitor/summary.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::packet_monitor {

struct MonitorDeps {
	std::filesystem::path data_dir;
	EnvLookup env;
	llm::Runner& llm;
	jobs::FifoQueue& analysis_queue;		//画面から頼まれた分析を 1 つずつ動かす
	chains::Ledger& chains;
	runtime::StopFlag stop;
	portus::Logger log;
	ConnectionReader read_connections = read_system_connections;
	ReverseLookup reverse_lookup = system_reverse_lookup;
};

//本体が動いている間だけ覚えておくもの (名前の控え・見た中身の控え・プロセスの控え) を持つ
//Thread-safety: thread-safe。経路のハンドラは HTTP サーバのスレッドから同時に動く
class Monitor {
public:
	explicit Monitor(MonitorDeps deps);

	[[nodiscard]] http::Routes routes();

private:
	//何なのかを LLM に推し量らせる頼み 1 つ
	struct Question {
		const char* kind;
		std::string title;
		std::string prompt;
		portus::Json (*read)(const std::string& reply);
	};

	[[nodiscard]] portus::Reply summary(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Json make_summary(double since_minutes, const SummaryOptions& options, std::size_t at_once, chains::Step& step);
	[[nodiscard]] portus::Reply processes(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply register_endpoint(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply unregister_endpoint(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply look_up_names(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply look_inside(const portus::RequestContext& ctx);

	//待ち行列に並べて、返事が来るまで待つ。失敗は空の返事になる (理由は行列の履歴に残る)
	[[nodiscard]] portus::Json answer(const Question& question);
	//名前が無ければ chains::Refusal
	[[nodiscard]] static Question endpoint_question(const portus::Json& body);
	[[nodiscard]] static Question process_question(const portus::Json& body);
	//チェーンの口。同じ行列に並べ、失敗は失敗のまま知らせる
	[[nodiscard]] chains::Order summary_order(const portus::Json& params);
	[[nodiscard]] chains::Order identify_order(const std::string& target, Question question);
	[[nodiscard]] chains::Order inspect_order(const portus::Json& params);
	//{ item, cached }
	[[nodiscard]] portus::Json look(const InspectionRequest& request, chains::Step& step);

	const MonitorDeps deps_;
	RegisteredEndpoints registered_;
	ReverseNames names_;
	ProcessWatch processes_;
	InspectionCache inspections_;
	std::mutex summary_mutex_;		//1 つ 32 MiB まで読むので、重ねて読まない
};

}
