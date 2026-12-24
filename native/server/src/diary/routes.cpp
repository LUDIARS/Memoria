// Domain: memo-and-diary
#include "diary/routes.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <lapilli/sqlite.hpp>
#include <portus/util.hpp>

#include "diary/calendar.hpp"
#include "diary/day_metrics.hpp"
#include "diary/diary_jobs.hpp"
#include "diary/github_access.hpp"
#include "diary/saved_things.hpp"
#include "diary/section_routes.hpp"
#include "diary/sections.hpp"
#include "diary/weekly_reports.hpp"
#include "github/api_client.hpp"
#include "github/token_check.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/local_time.hpp"

namespace memoria::server::diary {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kDefaultListLimit = 20;
constexpr double kMaxListLimit = 200;

using Deps = std::shared_ptr<const RouteDeps>;

Reply done() {
	return http::json_reply(Json::object({ { "ok", true } }));
}

Reply invalid_date() {
	return http::error_reply("invalid date", 400);
}

//?month=2026-01。形が違えば今月
std::string month_query(const RequestContext& ctx) {
	const std::optional<std::string> month = http::text_query(ctx, "month");
	if (month && http::looks_like_date(*month + "-01")) return *month;
	const js::LocalTime now = js::local_time(portus::now_ms());
	const std::string number = std::to_string(now.month);
	return std::to_string(now.year) + "-" + (number.size() < 2 ? "0" : "") + number;
}

Reply list_month(const Deps& deps, const RequestContext& ctx) {
	const std::string month = month_query(ctx);
	const DateRange range = month_range(month);
	Json items = deps->database.with([&](db::Database& db) { return list_entries(db, range.start, range.end); });
	return http::json_reply(Json::object({ { "month", month }, { "start", range.start }, { "end", range.end }, { "items", std::move(items) } }));
}

GithubAccess access_of(const Deps& deps) {
	return deps->database.with([&](db::Database& db) { return github_access(db, deps->env); });
}

//鍵は、あるかどうかだけを返す
Reply show_settings(const Deps& deps, const RequestContext&) {
	const GithubAccess access = access_of(deps);
	Json repos = Json::array();
	for (const std::string& repo : access.repos) repos.push_back(repo);
	return http::json_reply(Json::object({ { "github_user", access.user }, { "github_repos", std::move(repos) }, { "github_token_set", !access.token.empty() } }));
}

Reply change_settings(const Deps& deps, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	deps->database.with([&](db::Database& db) { save_github_access(db, js::string_only(body.at("github_token")), js::string_only(body.at("github_user"))); });
	return done();
}

Reply test_github(const Deps& deps, const RequestContext&) {
	const GithubAccess access = access_of(deps);
	if (access.token.empty()) return http::json_reply(Json::object({ { "ok", false }, { "error", "no token saved" } }));
	return http::json_reply(github::check_token(github::api_base(deps->env), access.token, access.user, deps->stop));
}

Reply show_day(const Deps& deps, const RequestContext& ctx) {
	const std::string date = http::text_param(ctx, "date");
	if (!http::looks_like_date(date)) return invalid_date();
	const auto [entry, live] = deps->database.with([&](db::Database& db) { return std::pair(deps->entries.find(db, date), aggregate_day(db, date, Lists::first_page)); });
	Json out = Json::object();
	if (entry.is_null()) out = Json::object({ { "date", date }, { "status", "absent" } });
	//書いたときの集計は大きく、画面は今の集計だけを使うので返さない
	for (const auto& [key, value] : entry.members()) {
		if (key != "metrics" && key != "metrics_json") out.set(key, value);
	}
	out.set("live_metrics", live);
	return http::json_reply(out);
}

ListPage page_query(const RequestContext& ctx) {
	return {
		.limit = std::min(http::number_query_or(ctx, "limit", kDefaultListLimit), kMaxListLimit),
		.offset = std::max(0.0, http::number_query_or(ctx, "offset", 0)),
	};
}

Reply list_bookmarks(const Deps& deps, const RequestContext& ctx) {
	const std::string date = http::text_param(ctx, "date");
	if (!http::looks_like_date(date)) return invalid_date();
	const bool is_accessed = http::text_query(ctx, "kind") == "accessed";
	const ListPage page = page_query(ctx);
	const Json lists = deps->database.with([&](db::Database& db) { return bookmarks_on(db, date, page); });
	return http::json_reply(Json::object({
		{ "items", lists.at(is_accessed ? "accessed" : "created") }, { "total", lists.at(is_accessed ? "accessed_total" : "created_total") },
		{ "offset", page.offset }, { "limit", page.limit },
	}));
}

//Array.prototype.slice の番号。負の数は後ろから数える
std::size_t slice_index(double index, std::size_t size) {
	const auto length = static_cast<double>(size);
	index = std::trunc(index);
	if (index < 0) index = std::max(0.0, length + index);
	return static_cast<std::size_t>(std::min(index, length));
}

Reply list_digs(const Deps& deps, const RequestContext& ctx) {
	const std::string date = http::text_param(ctx, "date");
	if (!http::looks_like_date(date)) return invalid_date();
	const ListPage page = page_query(ctx);
	const Json digs = deps->database.with([&](db::Database& db) { return digs_on(db, date); });
	const Json::Array& all = digs.items();
	Json items = Json::array();
	const std::size_t end = slice_index(page.offset + page.limit, all.size());
	for (std::size_t at = slice_index(page.offset, all.size()); at < end; ++at) items.push_back(dig_list_item(all[at]));
	return http::json_reply(Json::object({ { "items", std::move(items) }, { "total", all.size() }, { "offset", page.offset }, { "limit", page.limit } }));
}

Reply generate_day(const Deps& deps, const RequestContext& ctx) {
	const std::string date = http::text_param(ctx, "date");
	if (!http::looks_like_date(date)) return invalid_date();
	//積んだ仕事はすぐに動き始めるので、積む前の数に足す
	const std::size_t depth = deps->queued_diary_jobs() + kDiaryStages;
	deps->enqueue_diary(date, js::string_only(http::read_json_object(ctx).at("improve")).value_or(""));
	return http::json_reply(Json::object({ { "queued", true }, { "queue_depth", depth } }));
}

Reply change_day(const Deps& deps, const RequestContext& ctx) {
	const std::string date = http::text_param(ctx, "date");
	if (!http::looks_like_date(date)) return invalid_date();
	const std::optional<std::string> notes = js::string_only(http::read_json_object(ctx).at("notes"));
	return http::json_reply(deps->database.with([&](db::Database& db) {
		if (notes) {
			EntryPatch patch;
			patch.date = date;
			patch.notes = notes;
			deps->entries.save(db, patch);
		}
		return deps->entries.find(db, date);
	}));
}

Reply erase_day(const Deps& deps, const RequestContext& ctx) {
	const std::string date = http::text_param(ctx, "date");
	deps->database.with([&](db::Database& db) {
		lapilli::sqlite::Transaction transaction(db);
		deps->entries.remove(db, date);
		remove_sections(db, date);
		transaction.commit();
	});
	return done();
}

Reply list_weeks(const Deps& deps, const RequestContext& ctx) {
	const std::string month = month_query(ctx);
	return http::json_reply(Json::object({ { "month", month }, { "items", deps->database.with([&](db::Database& db) { return list_weekly(db, month); }) } }));
}

Reply show_week(const Deps& deps, const RequestContext& ctx) {
	const std::string start = http::text_param(ctx, "weekStart");
	if (!http::looks_like_date(start)) return http::error_reply("invalid week_start", 400);
	const Json report = deps->database.with([&](db::Database& db) { return find_weekly(db, start); });
	if (!report.is_null()) return http::json_reply(report);
	const Week week = week_of(start);
	return http::json_reply(Json::object({
		{ "week_start", week.range.start }, { "week_end", week.range.end }, { "month", week.month }, { "week_in_month", week.week_in_month }, { "status", "absent" },
	}));
}

Reply generate_week(const Deps& deps, const RequestContext& ctx) {
	const std::string start = http::text_param(ctx, "weekStart");
	if (!http::looks_like_date(start)) return http::error_reply("invalid week_start", 400);
	const DateRange range = week_of(start).range;
	deps->enqueue_weekly(range.start);
	return http::json_reply(Json::object({ { "queued", true }, { "week_start", range.start }, { "week_end", range.end } }));
}

Reply erase_week(const Deps& deps, const RequestContext& ctx) {
	deps->database.with([&](db::Database& db) { remove_weekly(db, http::text_param(ctx, "weekStart")); });
	return done();
}

}

http::Routes routes(RouteDeps route_deps) {
	const Deps deps = std::make_shared<const RouteDeps>(std::move(route_deps));
	const auto route = [&](const char* method, const char* path, Reply (*handler)(const Deps&, const RequestContext&)) {
		return portus::RouteDef(method, path, [deps, handler](RequestContext& ctx) { return handler(deps, ctx); });
	};
	http::Routes table = section_routes(deps->database);
	http::append(table, {
		route("GET", "/api/diary", list_month),
		route("GET", "/api/diary/settings", show_settings),
		route("POST", "/api/diary/settings", change_settings),
		route("POST", "/api/diary/test-github", test_github),
		route("GET", "/api/diary/{date}", show_day),
		route("GET", "/api/diary/{date}/bookmarks", list_bookmarks),
		route("GET", "/api/diary/{date}/digs", list_digs),
		route("POST", "/api/diary/{date}/generate", generate_day),
		route("PATCH", "/api/diary/{date}", change_day),
		route("DELETE", "/api/diary/{date}", erase_day),
		route("GET", "/api/weekly", list_weeks),
		route("GET", "/api/weekly/{weekStart}", show_week),
		route("POST", "/api/weekly/{weekStart}/generate", generate_week),
		route("DELETE", "/api/weekly/{weekStart}", erase_week),
	});
	return table;
}

}
