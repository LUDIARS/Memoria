// Domain: clever-search
#include "clever_search/routes.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <exception>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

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

struct Found {
	std::vector<Json> hits;
	Json unavailable = Json::array();		//読めなかった情報源 (source_type)
};

Found search(db::SharedDatabase& database, const ReadTasks& read_tasks, const std::string& normalized_query, const portus::Logger& log) {
	const Json documents = database.with([&](db::Database& db) { return search_documents(db, normalized_query); });
	Found found;
	//手元の表に残っている古いタスクは使わない
	std::ranges::copy_if(documents.items(), std::back_inserter(found.hits), [](const Json& hit) { return hit.at("source_type").as_string() != "task"; });
	try {
		std::ranges::move(matching_tasks(read_tasks(), normalized_query), std::back_inserter(found.hits));
	} catch (const std::exception& error) {
		log.warn(std::string("[clever-search] could not read the tasks: ") + error.what());		//手元の索引で見つかったものは返す
		found.unavailable.push_back("task");
	}
	return found;
}

Reply report_reply(const Json& id, bool is_cached, Clock::time_point started, Json report) {
	return http::json_reply(Json::object({ { "reportId", id }, { "cached", is_cached }, { "retrievalElapsedMs", std::round(elapsed_ms(started)) }, { "report", std::move(report) } }));
}

Reply answer(db::SharedDatabase& database, const ReadTasks& read_tasks, const RequestContext& ctx) {
	const Clock::time_point started = Clock::now();
	const Json body = http::read_json(ctx).value_or(Json());
	if (!body.at("query").is_string()) return http::error_reply("query must be a string", 400);
	const std::string normalized = normalize_query(body.at("query").as_string());
	if (normalized.empty()) return http::error_reply("query is required", 400);
	if (std::ranges::count_if(normalized, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }) > kMaxQueryCharacters) {
		return http::error_reply("query must be 120 characters or fewer", 400);
	}
	const Json* refresh = body.find("refresh");
	if (refresh && !refresh->is_bool()) return http::error_reply("refresh must be a boolean", 400);
	if (!refresh || !refresh->as_bool()) {
		const Json known = database.with([&](db::Database& db) { return latest_report(db, normalized); });
		Json saved = known.is_null() ? Json() : parse_report(known);
		//足りない所のあるレポートは使い回さず、読めるようになっていれば作り直す
		if (!known.is_null() && saved.at("unavailable").items().empty()) return report_reply(known.at("id"), true, started, std::move(saved));
	}
	const Clock::time_point search_started = Clock::now();
	Found found = search(database, read_tasks, normalized, ctx.log);
	const std::string query(portus::ecma_trim(body.at("query").as_string()));
	Json report = build_report(query, normalized, std::move(found.hits), { .now_ms = portus::now_ms(), .elapsed_ms = elapsed_ms(search_started), .pick = random_below });
	if (!found.unavailable.items().empty()) report.set("unavailable", std::move(found.unavailable));
	const std::int64_t id = database.with([&](db::Database& db) { return save_report(db, report); });
	return report_reply(id, false, started, std::move(report));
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

http::Routes routes(db::SharedDatabase& database, ReadTasks read_tasks) {
	return http::same_machine_only({
		portus::RouteDef("POST", "/api/clever-search", [&database, read_tasks = std::move(read_tasks)](RequestContext& ctx) { return answer(database, read_tasks, ctx); }),
		portus::RouteDef("GET", "/api/clever-search/reports", [&database](RequestContext& ctx) { return history(database, ctx); }),
		portus::RouteDef("GET", "/api/clever-search/reports/{id}", [&database](RequestContext& ctx) { return saved_report(database, ctx); }),
	});
}

}
