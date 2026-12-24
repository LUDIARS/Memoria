// Domain: network-monitor
#include "packet_monitor/process_traffic.hpp"

#include <algorithm>
#include <cstddef>
#include <set>
#include <utility>

#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::packet_monitor {

using portus::Json;

namespace {

constexpr std::int64_t kKeepMs = 30'000;
constexpr double kMaxMinutes = 60;
constexpr std::size_t kMaxReasonUnits = 200;
constexpr double kFirstEphemeralPort = 49152;		//Windows が自分から繋ぐときに使う番号の始まり

using Flows = trends::Tally<ProcessFlow>;

struct Bucket {
	std::set<double> pids;
	std::set<std::string> paths;
	Flows outbound;
	Flows inbound;
};

std::string remote_key(const std::string& protocol, const std::string& address, double port) {
	return protocol + "|" + address + "|" + js::to_string(Json(port));
}

//どちらから繋いだか。書かれていなければ、ポートの番号から推し量る
bool is_outbound(const Connection& connection) {
	if (connection.initiated == "true") return true;
	if (connection.initiated == "false") return false;
	return connection.local_port >= kFirstEphemeralPort || connection.remote_port < kFirstEphemeralPort;
}

void add_connection(trends::Tally<Bucket>& buckets, const Connection& connection, const char* source) {
	Bucket& bucket = buckets[connection.process];
	bucket.pids.insert(connection.pid);
	if (!connection.path.empty()) bucket.paths.insert(connection.path);
	if (connection.remote_address.empty()) return;
	Flows& flows = is_outbound(connection) ? bucket.outbound : bucket.inbound;
	ProcessFlow& flow = flows[remote_key(connection.protocol, connection.remote_address, connection.remote_port)];
	if (flow.count == 0) flow = { connection.protocol, connection.remote_address, connection.remote_port, 0, {} };
	++flow.count;
	if (std::ranges::find(flow.sources, source) == flow.sources.end()) flow.sources.emplace_back(source);
}

std::vector<ProcessFlow> by_count(const Flows& flows) {
	std::vector<ProcessFlow> sorted;
	for (const auto& [key, flow] : flows.entries()) sorted.push_back(flow);
	std::ranges::stable_sort(sorted, std::ranges::greater{}, &ProcessFlow::count);
	return sorted;
}

double total_of(const std::vector<ProcessFlow>& flows) {
	double total = 0;
	for (const ProcessFlow& flow : flows) total += flow.count;
	return total;
}

template <class T>
Json list_of(const std::vector<T>& values) {
	Json out = Json::array();
	for (const T& value : values) out.push_back(value);
	return out;
}

Json flows_view(const std::vector<ProcessFlow>& flows, std::size_t limit) {
	Json out = Json::array();
	for (std::size_t i = 0; i < std::min(flows.size(), limit); ++i) {
		const ProcessFlow& flow = flows[i];
		out.push_back(Json::object({
			{ "proto", flow.protocol }, { "remote_ip", flow.address }, { "remote_port", flow.port }, { "count", flow.count }, { "source", list_of(flow.sources) },
		}));
	}
	return out;
}

}

ProcessReport summarize_connections(const ConnectionSnapshot& snapshot) {
	trends::Tally<Bucket> buckets;
	for (const Connection& socket : snapshot.sockets) {
		if (!socket.process.empty() && socket.process != ".exe") add_connection(buckets, socket, "tcp_state");
	}
	for (const Connection& event : snapshot.events) {
		if (!event.process.empty()) add_connection(buckets, event, "sysmon");
	}

	ProcessReport report;
	for (const auto& [name, bucket] : buckets.entries()) {
		ProcessTraffic traffic{
			.process = name, .pids = { bucket.pids.begin(), bucket.pids.end() }, .paths = { bucket.paths.begin(), bucket.paths.end() },
			.outbound = by_count(bucket.outbound), .inbound = by_count(bucket.inbound), .total = 0,
		};
		traffic.total = total_of(traffic.outbound) + total_of(traffic.inbound);
		if (traffic.total > 0) report.processes.push_back(std::move(traffic));
	}
	std::ranges::stable_sort(report.processes, std::ranges::greater{}, &ProcessTraffic::total);
	report.has_sysmon = snapshot.has_sysmon;
	if (!snapshot.has_sysmon && !snapshot.sysmon_error.empty()) {
		report.reason = "Sysmon 取得失敗 (= 現在のソケット snapshot のみで集計): " + js::slice_units(snapshot.sysmon_error, kMaxReasonUnits);
	}
	report.generated_at = portus::iso_time(portus::now_ms());
	return report;
}

ProcessesByRemote ProcessReport::outbound_by_remote() const {
	ProcessesByRemote out;
	for (const ProcessTraffic& traffic : processes) {
		for (const ProcessFlow& flow : traffic.outbound) out[remote_key(flow.protocol, flow.address, flow.port)][traffic.process] += flow.count;
	}
	return out;
}

Json ProcessReport::view(std::size_t max_processes, std::size_t max_flows) const {
	Json items = Json::array();
	for (std::size_t i = 0; i < std::min(processes.size(), max_processes); ++i) {
		const ProcessTraffic& traffic = processes[i];
		items.push_back(Json::object({
			{ "process", traffic.process }, { "pids", list_of(traffic.pids) }, { "paths", list_of(traffic.paths) },
			{ "outbound", flows_view(traffic.outbound, max_flows) }, { "inbound", flows_view(traffic.inbound, max_flows) }, { "total_count", traffic.total },
		}));
	}
	return Json::object({
		{ "available", true }, { "reason", reason ? Json(*reason) : Json() }, { "sysmon_available", has_sysmon }, { "process_count", processes.size() },
		{ "processes", std::move(items) }, { "generated_at", generated_at },
	});
}

ProcessReport ProcessWatch::report(double since_minutes) {
	const double minutes = std::clamp(since_minutes, 1.0, kMaxMinutes);
	const std::lock_guard lock(mutex_);
	if (last_ && last_minutes_ == minutes && portus::now_ms() - last_at_ms_ < kKeepMs) return *last_;
	last_ = summarize_connections(read_(minutes));
	last_minutes_ = minutes;
	last_at_ms_ = portus::now_ms();
	return *last_;
}

}
