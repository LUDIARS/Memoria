// Domain: clever-search
#include "clever_search/routes.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "chains/side_by_side.hpp"
#include "clever_search/query.hpp"
#include "clever_search/report.hpp"
#include "clever_search/store.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"

namespace memoria::server::clever_search {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::ptrdiff_t kMaxQueryCharacters = 120;
constexpr double kDefaultReports = 20;
constexpr double kMaxReports = 100;
constexpr double kMaxSafeInteger = 9007199254740991.0;

double elapsed_ms(Clock::time_point since) {
	return std::chrono::duration<double, std::milli>(Clock::now() - since).count();
}

std::size_t random_below(std::size_t count) {
	thread_local std::mt19937_64 engine{ std::random_device{}() };
	return std::uniform_int_distribution<std::size_t>(0, count - 1)(engine);
}

const chains::Operation kSearch{ .number = 0x1067, .root = "clever-search", .timeout_ms = 25'000, .lane = "clever-search", .max_running = 4, .is_same_machine_only = true, .is_durable = true };

struct SearchDeps {
	db::SharedDatabase& database;
	ReadTasks read_tasks;
	chains::Ledger& chains;
	portus::Logger log;
};

struct Found {
	std::vector<Json> hits;
	Json unavailable = Json::array();		//読めなかった情報源 (source_type)
};

Found search(const SearchDeps& deps, const std::string& normalized_query, chains::Step& step) {
	Found found;
	std::vector<Json> tasks;
	chains::side_by_side(2, 2, [&](std::size_t i) {
		if (i == 0) {
			step.run({ .name = "documents", .failure = "storage-failed" }, [&](chains::Step& unit) {
				const Json documents = deps.database.with([&](db::Database& db) { return search_documents(db, normalized_query); });
				//手元の表に残っている古いタスクは使わない
				std::ranges::copy_if(documents.items(), std::back_inserter(found.hits), [](const Json& hit) { return hit.at("source_type").as_string() != "task"; });
				unit.result(Json::object({ { "hits", found.hits.size() } }));
			});
			return;
		}
		const std::optional<std::string> problem = step.attempt({ .name = "tasks", .failure = "actio-unavailable" }, [&](chains::Step& unit) {
			tasks = matching_tasks(deps.read_tasks(), normalized_query);
			unit.result(Json::object({ { "hits", tasks.size() } }));
		});
		if (!problem) return;
		deps.log.warn("[clever-search] could not read the tasks: " + *problem);		//手元の索引で見つかったものは返す
		found.unavailable.push_back("task");
	});
	std::ranges::move(tasks, std::back_inserter(found.hits));
	return found;
}

struct Question {
	std::string query;			//前後の空白を除いた、書いたままの言葉
	std::string normalized;
	bool is_refresh = false;	//覚えたものを使わない
};

//違えば chains::Refusal
Question read_question(const Json& body) {
	if (!body.at("query").is_string()) throw chains::invalid_argument("query must be a string");
	const std::string normalized = normalize_query(body.at("query").as_string());
	if (normalized.empty()) throw chains::invalid_argument("query is required");
	if (std::ranges::count_if(normalized, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }) > kMaxQueryCharacters) {
		throw chains::invalid_argument("query must be 120 characters or fewer");
	}
	const Json* refresh = body.find("refresh");
	if (refresh && !refresh->is_bool()) throw chains::invalid_argument("refresh must be a boolean");
	return { std::string(portus::ecma_trim(body.at("query").as_string())), normalized, refresh && refresh->as_bool() };
}

struct Made {
	Json id;
	bool is_cached = false;
	double elapsed_ms = 0;
	Json report;

	//報告には、当たった記録の全部が入って大きいので、チェーンでは番号だけを返す
	[[nodiscard]] Json summary() const { return Json::object({ { "reportId", id }, { "cached", is_cached }, { "retrievalElapsedMs", std::round(elapsed_ms) } }); }
};

Made make(const SearchDeps& deps, const Question& question, chains::Step& step) {
	const Clock::time_point started = Clock::now();
	if (!question.is_refresh) {
		const Json known = deps.database.with([&](db::Database& db) { return latest_report(db, question.normalized); });
		Json saved = known.is_null() ? Json() : parse_report(known);
		//足りない所のあるレポートは使い回さず、読めるようになっていれば作り直す
		if (!known.is_null() && saved.at("unavailable").items().empty()) return { known.at("id"), true, elapsed_ms(started), std::move(saved) };
	}
	const chains::Part searching{ .name = "hits" };
	const chains::Part reporting{ .name = "report", .failure = "storage-failed", .after = "hits", .effect = portus::UnitEffect::committed };
	step.plan(searching);
	step.plan(reporting);
	const Clock::time_point search_started = Clock::now();
	Found found = step.run(searching, [&](chains::Step& unit) { return search(deps, question.normalized, unit); });
	return step.run(reporting, [&](chains::Step& unit) {
		Json report = build_report(question.query, question.normalized, std::move(found.hits), { .now_ms = portus::now_ms(), .elapsed_ms = elapsed_ms(search_started), .pick = random_below });
		if (!found.unavailable.items().empty()) report.set("unavailable", std::move(found.unavailable));
		const std::int64_t id = deps.database.with([&](db::Database& db) { return save_report(db, report); });
		unit.result(Json::object({ { "reportId", id } }));
		return Made{ id, false, elapsed_ms(started), std::move(report) };
	});
}

Reply report_reply(const Json& id, bool is_cached, Clock::time_point started, Json report) {
	return http::json_reply(Json::object({ { "reportId", id }, { "cached", is_cached }, { "retrievalElapsedMs", std::round(elapsed_ms(started)) }, { "report", std::move(report) } }));
}

Reply answer(const SearchDeps& deps, const RequestContext& ctx) {
	Question question;
	try {
		question = read_question(http::read_json(ctx).value_or(Json()));
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	}
	Made made;
	Json out = deps.chains.run_here(kSearch.lane, question.normalized, [&](chains::Step& step) {
		made = make(deps, question, step);
		return made.summary();
	});
	out.set("report", std::move(made.report));
	return http::json_reply(out);
}

chains::Order search_order(const SearchDeps& deps, const Json& params) {
	const Question question = read_question(params);
	return { question.normalized, [deps, question](const chains::WorkPtr& work) {
		deps.chains.run_in_background(work, [deps, question](chains::Step& step) { return make(deps, question, step).summary(); });
	} };
}

//1 から 100 までの、余分な 0 や符号の無い整数だけ
std::optional<double> report_limit(const RequestContext& ctx) {
	const std::optional<std::string> text = ctx.query_first("limit");
	if (!text) return kDefaultReports;
	const bool is_plain = !text->empty() && text->front() != '0' && std::ranges::all_of(*text, [](char c) { return c >= '0' && c <= '9'; });
	const double limit = is_plain ? portus::js_number(*text).value_or(0) : 0;
	return limit >= 1 && limit <= kMaxReports ? std::optional(limit) : std::nullopt;
}

Reply history(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::optional<double> limit = report_limit(ctx);
	if (!limit) return http::error_reply("limit must be an integer from 1 to 100", 400);
	const Json rows = database.with([&](db::Database& db) { return list_reports(db, *limit); });
	Json items = Json::array();
	for (const Json& row : rows.items()) {
		items.push_back(Json::object({
			{ "id", row.at("id") }, { "query", row.at("query") }, { "totalHits", row.at("total_hits") }, { "searchElapsedMs", row.at("search_elapsed_ms") }, { "createdAt", row.at("created_at") },
		}));
	}
	return http::json_reply(Json::object({ { "items", std::move(items) } }));
}

Reply saved_report(db::SharedDatabase& database, const RequestContext& ctx) {
	const Clock::time_point started = Clock::now();
	const double id = http::number_param(ctx, "id");
	if (std::isnan(id) || id != std::trunc(id) || id < 1 || id > kMaxSafeInteger) return http::error_reply("invalid report id", 400);
	const Json row = database.with([&](db::Database& db) { return find_report(db, id); });
	if (row.is_null()) return http::error_reply("report not found", 404);
	return report_reply(row.at("id"), true, started, parse_report(row));
}

}

std::vector<Json> matching_tasks(const std::vector<Json>& tasks, const std::string& normalized_query) {
	const std::vector<std::string> terms = terms_of(normalized_query);
	std::vector<Json> out;
	for (const Json& task : tasks) {
		std::string content;
		for (const char* field : { "details", "category", "status", "creator_type" }) {
			if (js::truthy(task.at(field))) content += (content.empty() ? "" : " ") + js::to_string(task.at(field));
		}
		const std::string title = normalize_query(task.at("title").as_string());
		const std::string text = normalize_query(content);
		if (terms.empty() || !std::ranges::all_of(terms, [&](const std::string& term) { return title.contains(term) || text.contains(term); })) continue;
		const Json& updated_at = task.at("updated_at");
		Json hit = Json::object({
			{ "source_type", "task" }, { "source_id", js::to_string(task.at("id")) }, { "report_category", "action" }, { "title", task.at("title") }, { "content", content },
			{ "occurred_at", updated_at.is_null() ? task.at("created_at") : updated_at }, { "score", 0 },
		});
		if (const Json* kind = task.find("kind")) hit.set("source_subtype", *kind);
		out.push_back(std::move(hit));
	}
	return out;
}

http::Routes routes(db::SharedDatabase& database, ReadTasks read_tasks, chains::Ledger& ledger, const portus::Logger& log) {
	const SearchDeps deps{ database, std::move(read_tasks), ledger, log };
	return http::same_machine_only({
		chains::with_chain({ "POST", "/api/clever-search", [deps](RequestContext& ctx) { return answer(deps, ctx); } }, kSearch, [deps](const RequestContext&, const Json& params) { return search_order(deps, params); }, ledger),
		portus::RouteDef("GET", "/api/clever-search/reports", [&database](RequestContext& ctx) { return history(database, ctx); }),
		portus::RouteDef("GET", "/api/clever-search/reports/{id}", [&database](RequestContext& ctx) { return saved_report(database, ctx); }),
	});
}

}
