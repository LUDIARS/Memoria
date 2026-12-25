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
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/fitting.hpp"
#include "chains/number_text.hpp"
#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "jobs/queue_turn.hpp"
#include "js/coerce.hpp"
#include "packet_monitor/identification.hpp"
#include "packet_monitor/known_endpoints.hpp"
#include "packet_monitor/summary.hpp"

namespace memoria::server::packet_monitor {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr const char* kSummaryLane = "packet-summary";
constexpr const char* kIdentifyLane = "packet-identify";
constexpr const char* kInspectLane = "packet-inspect";
constexpr double kDefaultGroups = 20;
constexpr double kMaxGroups = 200;
constexpr std::size_t kAdaptersAtOnce = 4;
constexpr int kIdentifyTimeoutMs = 90'000;

const chains::Operation kSummary{ .number = 0x1838, .root = "packet-summary", .timeout_ms = 100'000, .lane = kSummaryLane, .is_same_machine_only = true, .is_read_only = true };
//列で 1 件待つことがある
const chains::Operation kIdentifyEndpoint{ .number = 0x1839, .root = "endpoint-identify", .timeout_ms = 190'000, .lane = kIdentifyLane, .max_running = 2, .is_same_machine_only = true, .is_read_only = true };
const chains::Operation kIdentifyProcess{ .number = 0x183a, .root = "process-identify", .timeout_ms = 190'000, .lane = kIdentifyLane, .max_running = 2, .is_same_machine_only = true, .is_read_only = true };
//通信の中身が入るので、記録に残さない (is_durable にしない)
const chains::Operation kInspect{ .number = 0x183b, .root = "packet-inspect", .timeout_ms = 20'000, .lane = kInspectLane, .is_same_machine_only = true, .is_read_only = true };

const chains::Part kCapture{ .name = "capture", .failure = "tshark-failed" };

//tshark を動かせなかった。画面の形は item() にある
class InspectionFailed : public chains::Failure {
public:
	explicit InspectionFailed(const Inspection& found)
		: chains::Failure(found.failure, std::string_view(found.failure) != "tshark-missing", found.item.at("error").as_string()), item_(found.item) {}

	[[nodiscard]] const Json& item() const { return item_; }

private:
	Json item_;
};

//Math.max(low, Math.min(high, Number(value) || fallback))
double limited(double value, double fallback, double low, double high) {
	return http::js_max(low, http::js_min(high, std::isnan(value) || value == 0 ? fallback : value));
}

double limited_query(const RequestContext& ctx, const char* name, double fallback, double low, double high) {
	return limited(http::number_query(ctx, name, fallback), fallback, low, high);
}

double or_else(double value, double fallback) {
	return std::isfinite(value) ? value : fallback;
}

std::string trimmed_field(const Json& body, const char* name) {
	return std::string(portus::ecma_trim(body.at(name).as_string()));
}

std::string now_text() {
	return portus::iso_time(portus::now_ms());
}

SummaryOptions summary_options(double since_minutes, double limit, bool resolves_names) {
	constexpr double kSecondsPerMinute = 60;
	constexpr double kMsPerSecond = 1000;
	return {
		.since_epoch = since_minutes > 0 ? std::floor(static_cast<double>(portus::now_ms()) / kMsPerSecond) - since_minutes * kSecondsPerMinute : 0,
		.limit = static_cast<std::size_t>(limit), .resolves_names = resolves_names,
	};
}

//チェーンの答え。中身は差し込み口ごとの単位にある
Json summary_counts(const Json& made) {
	return Json::object({ { "log_root", made.at("log_root") }, { "available", made.at("available") }, { "reason", made.at("reason") }, { "adapters", made.at("adapters").items().size() } });
}

//形が違えば chains::Refusal
InspectionRequest read_inspection(const Json& body) {
	InspectionRequest request;
	request.target = trimmed_field(body, "target");
	if (request.target.empty()) throw chains::invalid_argument("target is required");
	if (!is_inspectable(request.target)) throw chains::invalid_argument("target must be a valid IPv4 / IPv6 address or RFC 1035 hostname");
	const double index = js::to_number(body.find("adapter_index"));
	if (!std::isfinite(index)) throw chains::invalid_argument("adapter_index must be a number");
	request.adapter_index = limited(std::trunc(index), 1, 1, 99);
	request.max_packets = limited(js::to_number(body.find("max_packets")), 30, 1, 200);
	request.max_seconds = limited(js::to_number(body.find("max_seconds")), 5, 1, 15);
	return request;
}

//チェーンの答え。長い文は、入るところまで
Json shown_inspection(const Json& seen) {
	Json item = chains::numbers_as_text(seen.at("item"), { "max_packets", "max_seconds" });
	const std::string& text = seen.at("item").at("text").as_string();
	const std::string head = chains::fitting_text(text);
	item.set("text", head);
	item.set("textCut", head.size() < text.size());
	return Json::object({ { "item", std::move(item) }, { "cached", seen.at("cached") } });
}

}

Monitor::Monitor(MonitorDeps deps)
	: deps_(std::move(deps)), registered_(deps_.data_dir, deps_.log), names_(deps_.reverse_lookup), processes_(deps_.read_connections) {}

Reply Monitor::summary(const RequestContext& ctx) {
	const double since_minutes = http::js_max(0, http::number_query_or(ctx, "since_minutes", 0));
	const double limit = limited_query(ctx, "top_n", kDefaultGroups, 1, kMaxGroups);
	Json made;
	(void)deps_.chains.run_here(kSummaryLane, "", [&](chains::Step& step) {
		made = make_summary(since_minutes, summary_options(since_minutes, limit, ctx.query_first("resolve_ptr") != "0"), 1, step);
		return summary_counts(made);
	});
	return http::json_reply(made);
}

Json Monitor::make_summary(double since_minutes, const SummaryOptions& options, std::size_t at_once, chains::Step& step) {
	constexpr double kUsualProcessMinutes = 5;
	const std::optional<std::filesystem::path> log_root = find_log_root(deps_.env);
	if (!log_root) {
		return Json::object({
			{ "log_root", nullptr }, { "available", false }, { "reason", "PacketMonitor logs ディレクトリが見つかりません (E:\\Document\\Ars\\PacketMonitor\\logs 等)" },
			{ "adapters", Json::array() }, { "generated_at", now_text() },
		});
	}
	inspections_.clear();
	const std::lock_guard lock(summary_mutex_);
	const ProcessesByRemote processes = step.run({ .name = "processes", .failure = "connections-unreadable" }, [&](chains::Step& unit) {
		const ProcessReport report = processes_.report(since_minutes > 0 ? since_minutes : kUsualProcessMinutes);
		unit.result(Json::object({ { "processCount", report.processes.size() }, { "hasSysmon", report.has_sysmon } }));
		return report.outbound_by_remote();
	});
	Json adapters = summarize_adapters(*log_root, options, { .processes = processes, .registered = registered_, .names = names_ }, at_once, step);
	return Json::object({
		{ "log_root", shared::utf8_from_path(*log_root) }, { "available", true }, { "reason", nullptr }, { "adapters", std::move(adapters) }, { "generated_at", now_text() },
	});
}

chains::Order Monitor::summary_order(const Json& params) {
	const double since_minutes = http::js_max(0, or_else(js::to_number(params.find("since_minutes")), 0));
	const double limit = limited(js::to_number(params.find("top_n")), kDefaultGroups, 1, kMaxGroups);
	const bool resolves_names = !(params.at("resolve_ptr") == Json("0") || params.at("resolve_ptr") == Json(0) || params.at("resolve_ptr") == Json(false));
	return { "", [this, since_minutes, limit, resolves_names](const chains::WorkPtr& work) {
		deps_.chains.run_in_background(work, [this, since_minutes, limit, resolves_names](chains::Step& step) {
			return summary_counts(make_summary(since_minutes, summary_options(since_minutes, limit, resolves_names), kAdaptersAtOnce, step));
		});
	} };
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
	return http::json_reply(Json::object({ { "ok", registered_.remove(http::text_param(ctx, "key")) } }));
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

Json Monitor::answer(const Question& question) {
	const auto reply = std::make_shared<std::string>();
	deps_.analysis_queue.enqueue(Json::object({ { "kind", question.kind }, { "title", question.title } }), [&llm = deps_.llm, reply, prompt = question.prompt] {
		*reply = llm.run({ .task = llm::Task::endpoint_identify, .prompt = prompt, .tools = {}, .timeout_ms = kIdentifyTimeoutMs });
	}).wait();
	if (runtime::is_stopped(deps_.stop)) throw runtime::Stopped{};
	return question.read(*reply);
}

chains::Order Monitor::identify_order(const std::string& target, Question question) {
	return { target, [this, question = std::move(question)](const chains::WorkPtr& work) {
		const auto turn = std::make_shared<jobs::QueueTurn>(deps_.analysis_queue, Json::object({ { "kind", question.kind }, { "title", question.title } }));
		deps_.chains.run_in_background(work, [this, question, turn](chains::Step& step) {
			Json answer;
			step.run({ .name = "judge", .failure = "llm-failed" }, [&](chains::Step& unit) {
				turn->run(unit.stop(), [&] {
					const std::string reply = deps_.llm.run({ .task = llm::Task::endpoint_identify, .prompt = question.prompt, .tools = {}, .timeout_ms = kIdentifyTimeoutMs, .stop = unit.stop() });
					if (!has_answer(reply)) throw chains::Failure("unreadable-answer", true, "LLM の返事を読めませんでした");
					answer = chains::numbers_as_text(question.read(reply), { "confidence" });
				});
				unit.result(answer);
			});
			return answer;
		});
	} };
}

Monitor::Question Monitor::endpoint_question(const Json& body) {
	const std::string target = trimmed_field(body, "target");
	if (target.empty()) throw chains::invalid_argument("target is required");
	return { "packetmon_endpoint_identify", "🛡 接続先 AI 識別: " + target, endpoint_prompt(target, body), read_endpoint_reply };
}

Monitor::Question Monitor::process_question(const Json& body) {
	const std::string process = trimmed_field(body, "process");
	if (process.empty()) throw chains::invalid_argument("process is required");
	return { "packetmon_process_identify", "🔧 プロセス AI 解析: " + process, process_prompt(process, body), read_process_reply };
}

Json Monitor::look(const InspectionRequest& request, chains::Step& step) {
	if (const std::optional<Json> kept = inspections_.find(request)) return Json::object({ { "item", *kept }, { "cached", true } });
	const Inspection found = inspect(find_tshark(deps_.env), request, step.stop());
	inspections_.keep(request, found.item);
	if (*found.failure) throw InspectionFailed(found);
	return Json::object({ { "item", found.item }, { "cached", false } });
}

Reply Monitor::look_inside(const RequestContext& ctx) {
	const InspectionRequest request = read_inspection(http::read_json_object(ctx));
	Json seen;
	try {
		(void)deps_.chains.run_here(kInspectLane, "", [&](chains::Step& step) {
			step.run(kCapture, [&](chains::Step&) { seen = look(request, step); });
			return shown_inspection(seen);
		});
	} catch (const InspectionFailed& failure) {
		seen = Json::object({ { "item", failure.item() }, { "cached", false } });		//理由は item の error にある
	}
	return http::json_reply(seen);
}

chains::Order Monitor::inspect_order(const Json& params) {
	return { "", [this, request = read_inspection(params)](const chains::WorkPtr& work) {
		deps_.chains.run_in_background(work, [this, request](chains::Step& step) {
			return shown_inspection(step.run(kCapture, [&](chains::Step& unit) { return look(request, unit); }));
		});
	} };
}

http::Routes Monitor::routes() {
	//理由の付いた断りは、今の口では { error } にして返す
	const auto refusable = [](auto handler) {
		return [handler = std::move(handler)](RequestContext& ctx) {
			try {
				return handler(ctx);
			} catch (const chains::Refusal& refusal) {
				return http::error_reply(refusal.what(), refusal.status());
			}
		};
	};
	const auto identify = [this, refusable](const char* path, const chains::Operation& operation, Question (*question_of)(const Json& body)) {
		return chains::with_chain(portus::RouteDef("POST", path, refusable([this, question_of](RequestContext& ctx) { return http::json_reply(answer(question_of(http::read_json_object(ctx)))); })), operation,
			[this, question_of](const RequestContext&, const Json& params) {
				Question question = question_of(params);
				const std::string target = question.title;		//同じ相手を聞いている仕事があれば、そこへ相乗りする
				return identify_order(target, std::move(question));
			}, deps_.chains);
	};
	const auto route = [this](const char* method, const char* path, Reply (Monitor::*handler)(const RequestContext&)) {
		return portus::RouteDef(method, path, [this, handler](RequestContext& ctx) { return (this->*handler)(ctx); });
	};
	return {
		route("GET", "/api/packet-monitor/summary", &Monitor::summary),
		chains::chain_only("/api/packet-monitor/summary", kSummary, [this](const RequestContext&, const Json& params) { return summary_order(params); }, deps_.chains),
		portus::RouteDef("GET", "/api/packet-monitor/well-known", [](RequestContext&) { return http::json_reply(Json::object({ { "items", known_service_list() } })); }),
		route("GET", "/api/packet-monitor/processes", &Monitor::processes),
		portus::RouteDef("GET", "/api/packet-monitor/registered", [this](RequestContext&) { return http::json_reply(Json::object({ { "items", registered_.list() } })); }),
		route("POST", "/api/packet-monitor/registered", &Monitor::register_endpoint),
		route("DELETE", "/api/packet-monitor/registered/{key}", &Monitor::unregister_endpoint),
		route("POST", "/api/packet-monitor/lookup-ptr", &Monitor::look_up_names),
		identify("/api/packet-monitor/identify-with-ai", kIdentifyEndpoint, endpoint_question),
		identify("/api/packet-monitor/identify-process", kIdentifyProcess, process_question),
		chains::with_chain(portus::RouteDef("POST", "/api/packet-monitor/inspect", refusable([this](RequestContext& ctx) { return look_inside(ctx); })), kInspect,
			[this](const RequestContext&, const Json& params) { return inspect_order(params); }, deps_.chains),
	};
}

}
