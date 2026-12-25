// Domain: books
#include "books/routes.hpp"

#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "books/book_check.hpp"
#include "books/import.hpp"
#include "books/releases.hpp"
#include "books/shelf.hpp"
#include "books/suggestions.hpp"
#include "books/watch.hpp"
#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "input_check/checker.hpp"
#include "js/coerce.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::books {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxImportChars = 20 * 1024 * 1024;
constexpr std::size_t kMaxImportBytes = 64 * 1024 * 1024;

const chains::Operation kLookup{ .number = 0x1040, .root = "book-lookup", .timeout_ms = 245'000, .lane = kLookupLane, .max_running = 2, .is_same_machine_only = true, .is_read_only = true };
const chains::Operation kFill{ .number = 0x1041, .root = "book-fill", .timeout_ms = 250'000, .lane = kFillLane, .max_running = 2, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kBackfill{ .number = 0x1042, .root = "book-backfill", .timeout_ms = 1'260'000, .lane = kBackfillLane, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kReleases{ .number = 0x1043, .root = "book-releases", .timeout_ms = 3'610'000, .lane = kReleasesLane, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kSuggestions{ .number = 0x1044, .root = "book-suggestions", .timeout_ms = 900'000, .lane = kSuggestionsLane, .is_same_machine_only = true, .is_durable = true };
const chains::Operation kWeekly{ .number = 0x1045, .root = "book-weekly", .timeout_ms = 4'510'000, .lane = kReleasesLane, .is_same_machine_only = true, .is_durable = true };

Reply refusal(const char* message, const Json& issues) {
	return http::json_reply(Json::object({ { "error", message }, { "issues", issues } }), 400);
}

Json body_of(const RequestContext& ctx) {
	return http::read_json(ctx).value_or(Json());
}

std::optional<double> id_of(const RequestContext& ctx) {
	constexpr double kMaxSafeInteger = 9007199254740991.0;
	const double id = http::number_param(ctx, "id");
	return id > 0 && id <= kMaxSafeInteger && std::trunc(id) == id ? std::optional(id) : std::nullopt;
}

Reply show_books(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json query = portus::parse_query_string(ctx.raw_query);		//同じ名前が 2 つあれば後のもの
	input_check::Checker check;
	const auto number = [&](const char* key, double min, double max) -> std::optional<double> {
		const Json* const written = query.find(key);
		return written ? std::optional(check.integer_text(written->as_string(), { key }, min, max).as_number()) : std::nullopt;
	};
	const auto text = [&](const char* key, std::size_t max) {
		const Json* const written = query.find(key);
		return written ? check.text(written, { key }, { .max = max }).as_string() : std::string();
	};
	Filter filter;
	filter.min_rating = number("minRating", 1, 5);
	filter.words = text("q", 200);
	filter.tag = text("tag", 40);
	filter.limit = number("limit", 1, 1000).value_or(filter.limit);
	filter.offset = number("offset", 0, 1'000'000).value_or(filter.offset);
	if (const Json issues = check.take_issues(); !issues.items().empty()) return refusal("invalid books query", issues);
	return http::json_reply(database.with([&](db::Database& db) {
		Json books = Json::array();
		for (const Book& book : list(db, filter)) books.push_back(to_json(book));
		return Json::object({ { "books", std::move(books) }, { "counts", counts(db) } });
	}));
}

constexpr const char* kSameIsbn = "同じ ISBN の本がもうあります";

Reply add_book(db::SharedDatabase& database, const RequestContext& ctx) {
	const CheckedBook checked = check_new_book(body_of(ctx));
	if (!checked.issues.items().empty()) return refusal("invalid book", checked.issues);
	return database.with([&](db::Database& db) {
		if (is_isbn_taken(db, checked.book.at("isbn13"), std::nullopt)) return http::error_reply(kSameIsbn, 409);
		return http::json_reply(Json::object({ { "book", to_json(insert(db, checked.book, portus::now_ms())) } }), 201);
	});
}

Reply change_book(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::optional<double> id = id_of(ctx);
	if (!id) return http::error_reply("invalid book id", 400);
	const CheckedBook checked = check_book_patch(body_of(ctx));
	if (!checked.issues.items().empty()) return refusal("invalid patch", checked.issues);
	return database.with([&](db::Database& db) {
		if (is_isbn_taken(db, checked.book.at("isbn13"), id)) return http::error_reply(kSameIsbn, 409);
		const std::optional<Book> book = update(db, *id, checked.book, portus::now_ms());
		return book ? http::json_reply(Json::object({ { "book", to_json(*book) } })) : http::error_reply("book not found", 404);
	});
}

struct Asked {
	std::string title;
	std::string author;
};

//書誌を探す本。断るときは chains::Refusal
Asked asked_bibliography(const Json& body) {
	input_check::Checker check;
	if (check.object(&body, {})) {
		(void)check.text(body.find("query"), {}, { .min = 1, .max = 200 });
		if (const Json* author = body.find("author")) (void)check.text(author, {}, { .min = 1, .max = 120 });
	}
	if (!check.take_issues().items().empty()) throw chains::invalid_argument("検索語を1〜200文字で入力してください");
	return { std::string(portus::ecma_trim(body.at("query").as_string())), std::string(portus::ecma_trim(body.at("author").as_string())) };
}

Reply find_bibliography(Jobs& jobs, const RequestContext& ctx) {
	const Asked asked = asked_bibliography(body_of(ctx));
	return http::json_reply(lookup_view(jobs.look_up(asked.title, asked.author), asked.title));
}

Reply enrich_one(Jobs& jobs, const RequestContext& ctx) {
	const std::optional<double> id = id_of(ctx);
	if (!id) return http::error_reply("invalid book id", 400);
	const std::optional<Json> filled = jobs.enrich(*id);
	return filled ? http::json_reply(*filled) : http::error_reply("book not found", 404);
}

chains::Order filling(Jobs& jobs, const RequestContext& ctx) {
	const std::optional<double> id = id_of(ctx);
	if (!id) throw chains::invalid_argument("invalid book id");
	if (!jobs.database().with([&](db::Database& db) { return find(db, *id); })) throw chains::not_found("book not found");
	return { js::to_string(Json(*id)), [&jobs, id = *id](const chains::WorkPtr& work) { jobs.start_enrich(id, work); } };
}

Reply show_releases(db::SharedDatabase& database) {
	constexpr double kMaxShown = 100;
	return http::json_reply(database.with([&](db::Database& db) {
		Json targets = Json::array();
		for (const WatchTarget& target : watch_targets(db, load_config(db))) targets.push_back(to_json(target));
		return Json::object({ { "newReleases", list_releases(db, kMaxShown) }, { "watchTargets", std::move(targets) } });
	}));
}

//番号の行を消す (か、隠す)
Reply drop(db::SharedDatabase& database, const RequestContext& ctx, const char* bad_id, const char* missing, const std::function<bool(db::Database&, double)>& remove_row) {
	const std::optional<double> id = id_of(ctx);
	if (!id) return http::error_reply(bad_id, 400);
	const bool is_found = database.with([&](db::Database& db) { return remove_row(db, *id); });
	return is_found ? http::json_reply(Json::object({ { "ok", true } })) : http::error_reply(missing, 404);
}

Reply result_or_busy(const std::optional<Json>& result, const char* busy) {
	return result ? http::json_reply(Json::object({ { "result", *result } })) : http::error_reply(busy, 409);
}

Reply import_file(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = body_of(ctx);
	input_check::Checker check;
	std::string format = "auto";
	if (check.object(&body, {})) {
		(void)check.text(body.find("text"), { "text" }, { .min = 1, .max = kMaxImportChars, .is_trimmed = false });
		if (const Json* written = body.find("format")) format = check.choice(written, { "format" }, { "auto", "csv", "clippings" }).as_string();
	}
	if (const Json issues = check.take_issues(); !issues.items().empty()) return refusal("invalid import payload", issues);
	const std::vector<ReadingRecord> records = read_records(body.at("text").as_string(), format == "csv" ? RecordFormat::csv : format == "clippings" ? RecordFormat::clippings : RecordFormat::automatic);
	return http::json_reply(Json::object({ { "result", database.with([&](db::Database& db) { return import_records(db, records, portus::now_ms()); }) } }));
}

Reply replace_config(db::SharedDatabase& database, const RequestContext& ctx) {
	const CheckedConfig checked = check_config(body_of(ctx));
	if (!checked.issues.items().empty()) return refusal("invalid books config", checked.issues);
	return http::json_reply(database.with([&](db::Database& db) { return shown_config(save_config(db, keep_rakuten_id(load_config(db), checked.config))); }));
}

//本文を読まずに始める、重ねて動かさない仕事
chains::Prepare only_one(Jobs& jobs, const char* target, void (Jobs::*start)(const chains::WorkPtr&)) {
	return [&jobs, target, start](const RequestContext&, const Json&) {
		return chains::Order{ target, [&jobs, start](const chains::WorkPtr& work) { (jobs.*start)(work); } };
	};
}

//外の相手や LLM を待つもの。本体が終わるときに打ち切られたら 503
portus::RouteDef waiting_route(const char* path, std::function<Reply(const RequestContext&)> work) {
	return { "POST", path, [work = std::move(work)](RequestContext& ctx) {
		try {
			return work(ctx);
		} catch (const chains::Refusal& refusal) {
			return http::error_reply(refusal.what(), refusal.status());
		} catch (const runtime::Stopped&) {
			return http::error_reply("stopping", 503);
		}
	} };
}

}

http::Routes routes(Jobs& jobs, chains::Ledger& ledger) {
	db::SharedDatabase& database = jobs.database();
	const auto dismiss = [&database](const char* path, const char* bad_id, bool (*hide)(db::Database&, double, std::int64_t)) {
		return portus::RouteDef("POST", path, [&database, bad_id, hide](RequestContext& ctx) {
			return drop(database, ctx, bad_id, "not found", [hide](db::Database& db, double id) { return hide(db, id, portus::now_ms()); });
		});
	};
	return {
		portus::RouteDef("GET", "/api/books", [&database](RequestContext& ctx) { return show_books(database, ctx); }),
		portus::RouteDef("POST", "/api/books", [&database](RequestContext& ctx) { return add_book(database, ctx); }),
		portus::RouteDef("PATCH", "/api/books/{id}", [&database](RequestContext& ctx) { return change_book(database, ctx); }),
		portus::RouteDef("DELETE", "/api/books/{id}", [&database](RequestContext& ctx) { return drop(database, ctx, "invalid book id", "book not found", remove); }),
		chains::with_chain(waiting_route("/api/books/lookup", [&jobs](const RequestContext& ctx) { return find_bibliography(jobs, ctx); }), kLookup,
			[&jobs](const RequestContext&, const Json& params) {
				return chains::Order{ "", [&jobs, asked = asked_bibliography(params)](const chains::WorkPtr& work) { jobs.start_lookup(asked.title, asked.author, work); } };
			}, ledger),
		chains::with_chain(waiting_route("/api/books/{id}/enrich", [&jobs](const RequestContext& ctx) { return enrich_one(jobs, ctx); }), kFill,
			[&jobs](const RequestContext& ctx, const Json&) { return filling(jobs, ctx); }, ledger),
		chains::with_chain(waiting_route("/api/books/enrich-missing", [&jobs](const RequestContext&) { return result_or_busy(jobs.enrich_missing(), "書誌の補完が実行中です"); }), kBackfill,
			only_one(jobs, kOnlyTarget, &Jobs::start_enrich_missing), ledger),
		portus::RouteDef("GET", "/api/books/new-releases", [&database](RequestContext&) { return show_releases(database); }),
		chains::with_chain(waiting_route("/api/books/new-releases/check", [&jobs](const RequestContext&) { return result_or_busy(jobs.check_releases(), "新刊チェックが実行中です"); }), kReleases,
			only_one(jobs, kOnlyTarget, &Jobs::start_releases), ledger),
		dismiss("/api/books/new-releases/{id}/dismiss", "invalid release id", dismiss_release),
		portus::RouteDef("GET", "/api/books/suggestions", [&database](RequestContext&) { return http::json_reply(Json::object({ { "suggestions", database.with(list_suggestions) } })); }),
		chains::with_chain(waiting_route("/api/books/suggestions/refresh", [&jobs](const RequestContext&) { return result_or_busy(jobs.refresh_suggestions(), "サジェスト生成が実行中です"); }), kSuggestions,
			only_one(jobs, kOnlyTarget, &Jobs::start_suggestions), ledger),
		dismiss("/api/books/suggestions/{id}/dismiss", "invalid suggestion id", dismiss_suggestion),
		chains::with_chain(waiting_route("/api/books/run-weekly", [&jobs](const RequestContext&) { return result_or_busy(jobs.run_weekly(portus::now_ms()), "巡回が実行中です"); }), kWeekly,
			only_one(jobs, kWeeklyTarget, &Jobs::start_weekly), ledger),
		portus::RouteDef("GET", "/api/books/import/state", [&database](RequestContext&) { return http::json_reply(Json::object({ { "state", database.with(import_state) } })); }),
		portus::RouteDef("POST", "/api/books/import", [&database](RequestContext& ctx) { return import_file(database, ctx); }).with_body_limit(kMaxImportBytes),
		portus::RouteDef("GET", "/api/books/config", [&database](RequestContext&) { return http::json_reply(shown_config(database.with(load_config))); }),
		portus::RouteDef("PUT", "/api/books/config", [&database](RequestContext& ctx) { return replace_config(database, ctx); }),
	};
}

}
