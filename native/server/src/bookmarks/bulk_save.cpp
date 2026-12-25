// Domain: memo-and-diary
#include "bookmarks/bulk_save.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "chains/refusal.hpp"
#include "chains/routes.hpp"
#include "chains/side_by_side.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"

namespace memoria::server::bookmarks {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxUrls = 50;
constexpr std::size_t kBatch = 5;
constexpr std::size_t kBatchesAtOnce = 2;		//いくつものサイトへ、1 度に取りに行く数
constexpr const char* kLane = "page-save";

bool is_http_url(const Json& url) {
	return url.is_string() && (portus::starts_with(url.as_string(), "http://") || portus::starts_with(url.as_string(), "https://"));
}

//保存したものは「まだ保存していない履歴」から外す
void forget_visit(db::SharedDatabase& database, const std::string& url) {
	database.with([&](db::Database& db) { db.prepare("DELETE FROM page_visits WHERE url = ?").bind_all(url).run(); });
}

//履歴に残っている題名。無ければ空
std::string visited_title(db::SharedDatabase& database, const std::string& url) {
	return database.with([&](db::Database& db) {
		return db.prepare("SELECT title FROM page_visits WHERE url = ?").bind_all(url).first([](const auto& row) { return row.column_text(0); }).value_or("");
	});
}

Json duplicate_result(const std::string& url, std::int64_t id) {
	return Json::object({ { "url", url }, { "status", "duplicate" }, { "id", id } });
}

Json save_new(const BulkSaveDeps& deps, const std::string& url, const runtime::StopFlag& stop) {
	const std::string visited = visited_title(deps.database, url);
	const FetchedPage page = deps.fetch_page(url, stop);
	const std::string title = !visited.empty() ? visited : !page.title.empty() ? page.title : url;
	const SavedPage saved = save_page(deps.database, deps.files, url, title, page.html);
	if (!saved.duplicate) summarize_if_automatic(deps.database, deps.summaries, saved.id);
	forget_visit(deps.database, url);
	return saved.duplicate ? duplicate_result(url, saved.id) : Json::object({ { "url", url }, { "status", "queued" }, { "id", saved.id } });
}

//本文の urls。断るときは chains::Refusal
Json wanted_urls(const Json& body) {
	const Json& urls = body.at("urls");
	if (!urls.is_array()) throw chains::invalid_argument("urls[] required");
	if (urls.items().size() > kMaxUrls) throw chains::invalid_argument("urls must be " + std::to_string(kMaxUrls) + " or fewer");
	return urls;
}

chains::Part batch_part(std::size_t index) {
	return { .name = "save-batch", .key = "b" + std::to_string(index + 1), .is_required = false, .failure = "storage-failed", .effect = portus::UnitEffect::committed };
}

//first から 1 束。結果を out の同じ場所に入れる
void save_batch(const BulkSaveDeps& deps, const std::vector<Json>& urls, std::size_t first, std::vector<Json>& out, chains::Step& unit) {
	Json results = Json::array();
	for (std::size_t i = first; i < std::min(first + kBatch, urls.size()); ++i) {
		if (runtime::is_stopped(unit.stop())) throw runtime::Stopped{};
		try {
			out[i] = save_url(deps, urls[i], unit.stop());
		} catch (const std::exception& error) {
			throw chains::Failure("storage-failed", true, error.what(), i == first ? portus::UnitEffect::none : portus::UnitEffect::partial);
		}
		results.push_back(out[i]);
	}
	unit.result(Json::object({ { "results", std::move(results) } }));
}

Json save_all(const BulkSaveDeps& deps, const Json& wanted, std::size_t at_once, chains::Step& step) {
	const std::vector<Json>& urls = wanted.items();
	std::vector<Json> results(urls.size());
	const std::size_t batches = (urls.size() + kBatch - 1) / kBatch;
	for (std::size_t i = 0; i < batches; ++i) step.plan(batch_part(i));
	chains::side_by_side(batches, at_once, [&](std::size_t i) {
		const std::optional<std::string> problem = step.attempt(batch_part(i), [&](chains::Step& unit) { save_batch(deps, urls, i * kBatch, results, unit); });
		if (!problem) return;
		for (std::size_t at = i * kBatch; at < std::min((i + 1) * kBatch, urls.size()); ++at) {
			if (results[at].is_null()) results[at] = Json::object({ { "url", js::to_string(urls[at]) }, { "status", "error" }, { "error", *problem } });
		}
	});
	return Json::object({ { "results", Json(std::move(results)) } });
}

//今の口。1 件ずつ順に、全部終わるまで待つ
Reply save_and_wait(const BulkSaveDeps& deps, chains::Ledger& ledger, const RequestContext& ctx) {
	try {
		const Json urls = wanted_urls(http::read_json_object(ctx));
		return http::json_reply(ledger.run_here(kLane, "", [&](chains::Step& step) { return save_all(deps, urls, 1, step); }));
	} catch (const chains::Refusal& refusal) {
		return http::error_reply(refusal.what(), refusal.status());
	} catch (const runtime::Stopped&) {
		return http::error_reply("stopping", 503);
	}
}

}

Json save_url(const BulkSaveDeps& deps, const Json& wanted, const runtime::StopFlag& stop) {
	if (!is_http_url(wanted)) return Json::object({ { "url", js::to_string(wanted) }, { "status", "skipped" }, { "error", "invalid url" } });
	const std::string& url = wanted.as_string();
	if (const auto existing = find_saved(deps.database, url)) {
		forget_visit(deps.database, url);
		return duplicate_result(url, *existing);
	}
	try {
		return save_new(deps, url, stop);
	} catch (const std::exception& error) {
		return Json::object({ { "url", url }, { "status", "error" }, { "error", error.what() } });
	}
}

http::Routes bulk_save_routes(const BulkSaveDeps& deps, chains::Ledger& ledger) {
	const auto route = [&](const char* path, std::uint16_t number, const char* root) {
		return chains::with_chain({ "POST", path, [deps, &ledger](RequestContext& ctx) { return save_and_wait(deps, ledger, ctx); } },
			{ .number = number, .root = root, .timeout_ms = 770'000, .lane = kLane, .is_durable = true },
			[deps, &ledger](const RequestContext&, const Json& params) {
				return chains::Order{ "", [deps, &ledger, urls = wanted_urls(params)](const chains::WorkPtr& work) {
					ledger.run_in_background(work, [deps, urls](chains::Step& step) { return save_all(deps, urls, kBatchesAtOnce, step); });
				} };
			}, ledger);
	};
	return { route("/api/visits/bookmark", 0x1032, "page-save"), route("/api/dig/{id}/save", 0x1033, "dig-page-save") };
}

}
