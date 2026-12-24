// Domain: network-monitor
#include "packet_monitor/routes.hpp"

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "packet_monitor/identification.hpp"
#include "packet_monitor/known_endpoints.hpp"
#include "packet_monitor/summary.hpp"

namespace memoria::server::packet_monitor {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

//Math.max(low, Math.min(high, Number(value) || fallback))
double limited(double value, double fallback, double low, double high) {
	return http::js_max(low, http::js_min(high, std::isnan(value) || value == 0 ? fallback : value));
}

double limited_query(const RequestContext& ctx, const char* name, double fallback, double low, double high) {
	return limited(http::number_query(ctx, name, fallback), fallback, low, high);
}

std::string trimmed_field(const Json& body, const char* name) {
	return std::string(portus::ecma_trim(body.at(name).as_string()));
}

std::string now_text() {
	return portus::iso_time(portus::now_ms());
}

}

Monitor::Monitor(MonitorDeps deps)
	: deps_(std::move(deps)), registered_(deps_.data_dir, deps_.log), names_(deps_.reverse_lookup), processes_(deps_.read_connections) {}

Reply Monitor::summary(const RequestContext& ctx) {
	constexpr double kSecondsPerMinute = 60;
	constexpr double kMsPerSecond = 1000;
	constexpr double kUsualProcessMinutes = 5;
	const std::optional<std::filesystem::path> log_root = find_log_root(deps_.env);
	if (!log_root) {
		return http::json_reply(Json::object({
			{ "log_root", nullptr }, { "available", false }, { "reason", "PacketMonitor logs ディレクトリが見つかりません (E:\\Document\\Ars\\PacketMonitor\\logs 等)" },
			{ "adapters", Json::array() }, { "generated_at", now_text() },
		}));
	}
	const double since_minutes = http::js_max(0, http::number_query_or(ctx, "since_minutes", 0));
	const SummaryOptions options{
		.since_epoch = since_minutes > 0 ? std::floor(static_cast<double>(portus::now_ms()) / kMsPerSecond) - since_minutes * kSecondsPerMinute : 0,
		.limit = static_cast<std::size_t>(limited_query(ctx, "top_n", 20, 1, 200)),
		.resolves_names = ctx.query_first("resolve_ptr") != "0",
	};
	inspections_.clear();
	const std::lock_guard lock(summary_mutex_);
	const ProcessesByRemote processes = processes_.report(since_minutes > 0 ? since_minutes : kUsualProcessMinutes).outbound_by_remote();
	Json adapters = summarize_adapters(*log_root, options, { .processes = processes, .registered = registered_, .names = names_ });
	return http::json_reply(Json::object({
		{ "log_root", shared::utf8_from_path(*log_root) }, { "available", true }, { "reason", nullptr }, { "adapters", std::move(adapters) }, { "generated_at", now_text() },
	}));
}

Reply Monitor::processes(const RequestContext& ctx) {
	const double since_minutes = limited_query(ctx, "since_minutes", 5, 1, 60);
	const auto max_processes = static_cast<std::size_t>(limited_query(ctx, "top_n", 30, 1, 200));
	const auto max_flows = static_cast<std::size_t>(limited_query(ctx, "per_proc_top", 10, 1, 50));
	return http::json_reply(processes_.report(since_minutes).view(max_processes, max_flows));
}

Reply Monitor::register_endpoint(const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string key = trimmed_field(body, "key");
	if (key.empty()) return http::error_reply("key is required", 400);
	return http::json_reply(Json::object({ { "item", registered_.add(key, body.at("note").as_string()) } }), 201);
}

Reply Monitor::unregister_endpoint(const RequestContext& ctx) {
	//Node 版は、復号された変数をもう一度復号する。画面が "%" を含む鍵を消せないのも同じ
	std::string key;
	if (!portus::percent_decode_strict(http::text_param(ctx, "key"), key)) throw std::runtime_error("URI malformed");
	return http::json_reply(Json::object({ { "ok", registered_.remove(key) } }));
}

Reply Monitor::look_up_names(const RequestContext& ctx) {
	constexpr std::size_t kMaxAddresses = 20;
	const Json body = http::read_json_object(ctx);
	std::vector<std::string> addresses;
	for (const Json& address : body.at("ips").items()) {
		if (address.is_string() && addresses.size() < kMaxAddresses) addresses.push_back(address.as_string());
	}
	if (addresses.empty()) return http::error_reply("ips[] is required", 400);
	const std::chrono::milliseconds patience(static_cast<std::int64_t>(limited(js::to_number(body.find("timeout_ms")), 3000, 100, 5000)));
	const auto names = names_.names_of(addresses, patience, body.at("force").as_bool());
	Json results = Json::array();
	for (const std::string& address : addresses) results.push_back(Json::object({ { "ip", address }, { "name", names.at(address) } }));
	return http::json_reply(Json::object({ { "results", std::move(results) } }));
}

std::string Monitor::ask(const char* kind, const std::string& title, const std::string& prompt) {
	constexpr int kTimeoutMs = 90'000;
	const auto reply = std::make_shared<std::string>();
	deps_.analysis_queue.enqueue(Json::object({ { "kind", kind }, { "title", title } }), [&llm = deps_.llm, reply, prompt] {
		*reply = llm.run({ .task = llm::Task::endpoint_identify, .prompt = prompt, .tools = {}, .timeout_ms = kTimeoutMs });
	}).wait();
	if (runtime::is_stopped(deps_.stop)) throw runtime::Stopped{};
	return *reply;
}

Reply Monitor::identify_endpoint(const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string target = trimmed_field(body, "target");
	if (target.empty()) return http::error_reply("target is required", 400);
	return http::json_reply(read_endpoint_reply(ask("packetmon_endpoint_identify", "🛡 接続先 AI 識別: " + target, endpoint_prompt(target, body))));
}

Reply Monitor::identify_process(const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string process = trimmed_field(body, "process");
	if (process.empty()) return http::error_reply("process is required", 400);
	return http::json_reply(read_process_reply(ask("packetmon_process_identify", "🔧 プロセス AI 解析: " + process, process_prompt(process, body))));
}

Reply Monitor::look_inside(const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	InspectionRequest request;
	request.target = trimmed_field(body, "target");
	if (request.target.empty()) return http::error_reply("target is required", 400);
	if (!is_inspectable(request.target)) return http::error_reply("target must be a valid IPv4 / IPv6 address or RFC 1035 hostname", 400);
	const double index = js::to_number(body.find("adapter_index"));
	if (!std::isfinite(index)) return http::error_reply("adapter_index must be a number", 400);
	request.adapter_index = limited(std::trunc(index), 1, 1, 99);
	request.max_packets = limited(js::to_number(body.find("max_packets")), 30, 1, 200);
	request.max_seconds = limited(js::to_number(body.find("max_seconds")), 5, 1, 15);

	if (const std::optional<Json> kept = inspections_.find(request)) return http::json_reply(Json::object({ { "item", *kept }, { "cached", true } }));
	const Json result = inspect(find_tshark(deps_.env), request, deps_.stop);
	inspections_.keep(request, result);
	return http::json_reply(Json::object({ { "item", result }, { "cached", false } }));
}

http::Routes Monitor::routes() {
	const auto route = [this](const char* method, const char* path, Reply (Monitor::*handler)(const RequestContext&)) {
		return portus::RouteDef(method, path, [this, handler](RequestContext& ctx) { return (this->*handler)(ctx); });
	};
	return {
		route("GET", "/api/packet-monitor/summary", &Monitor::summary),
		portus::RouteDef("GET", "/api/packet-monitor/well-known", [](RequestContext&) { return http::json_reply(Json::object({ { "items", known_service_list() } })); }),
		route("GET", "/api/packet-monitor/processes", &Monitor::processes),
		portus::RouteDef("GET", "/api/packet-monitor/registered", [this](RequestContext&) { return http::json_reply(Json::object({ { "items", registered_.list() } })); }),
		route("POST", "/api/packet-monitor/registered", &Monitor::register_endpoint),
		route("DELETE", "/api/packet-monitor/registered/{key}", &Monitor::unregister_endpoint),
		route("POST", "/api/packet-monitor/lookup-ptr", &Monitor::look_up_names),
		route("POST", "/api/packet-monitor/identify-with-ai", &Monitor::identify_endpoint),
		route("POST", "/api/packet-monitor/identify-process", &Monitor::identify_process),
		route("POST", "/api/packet-monitor/inspect", &Monitor::look_inside),
	};
}

}
