// Domain: network-monitor
#pragma once
//通信の記録 (/api/packet-monitor/*)
#include <filesystem>
#include <mutex>
#include <string>

#include <portus/log.hpp>

#include "config.hpp"
#include "http/route_table.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "packet_monitor/inspection.hpp"
#include "packet_monitor/process_traffic.hpp"
#include "packet_monitor/registered_endpoints.hpp"
#include "packet_monitor/reverse_names.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::packet_monitor {

struct MonitorDeps {
	std::filesystem::path data_dir;
	EnvLookup env;
	llm::Runner& llm;
	jobs::FifoQueue& analysis_queue;		//画面から頼まれた分析を 1 つずつ動かす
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
	[[nodiscard]] portus::Reply summary(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply processes(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply register_endpoint(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply unregister_endpoint(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply look_up_names(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply identify_endpoint(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply identify_process(const portus::RequestContext& ctx);
	[[nodiscard]] portus::Reply look_inside(const portus::RequestContext& ctx);

	//待ち行列に並べて、返事が来るまで待つ。失敗は空の返事になる (理由は行列の履歴に残る)
	[[nodiscard]] std::string ask(const char* kind, const std::string& title, const std::string& prompt);

	const MonitorDeps deps_;
	RegisteredEndpoints registered_;
	ReverseNames names_;
	ProcessWatch processes_;
	InspectionCache inspections_;
	std::mutex summary_mutex_;		//1 つ 32 MiB まで読むので、重ねて読まない
};

}
