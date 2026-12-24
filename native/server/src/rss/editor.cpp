// Domain: feed-ingestion
#include "rss/editor.hpp"

#include <algorithm>
#include <exception>
#include <vector>

#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/local_time.hpp"
#include "net/web_url.hpp"
#include "rss/articles.hpp"
#include "rss/prompts.hpp"
#include "rss/text.hpp"

namespace memoria::server::rss {

using portus::Json;

namespace {

constexpr int kScoreTimeoutMs = 30'000;
constexpr int kSummaryTimeoutMs = 40'000;
constexpr int kDigestTimeoutMs = 90'000;
constexpr std::chrono::milliseconds kPageTimeout{ 15'000 };
constexpr double kDigestHours = 36;
constexpr double kDigestArticles = 15;
constexpr std::size_t kMaxErrorUnits = 120;

//合ったテーマの重みを掛けた点
double weighted(const Judgement& judgement, const std::vector<Interest>& interests) {
	const auto matched = std::ranges::find_if(interests, [&](const Interest& interest) { return judgement.matched == interest.label; });
	return std::min(1.0, judgement.score * (matched == interests.end() ? 1.0 : matched->weight));
}

Json save_digest(db::Database& db, const std::string& content, const Json& articles) {
	Json ids = Json::array();
	for (const Json& article : articles.items()) ids.push_back(article.at("id"));
	const std::string date = js::local_date(portus::now_ms());
	db::execute(db, R"sql(
		INSERT INTO rss_digests (date, content, article_ids, created_at)
		VALUES (?, ?, ?, datetime('now'))
		ON CONFLICT(date) DO UPDATE SET
		  content = excluded.content,
		  article_ids = excluded.article_ids,
		  created_at = excluded.created_at)sql", { date, content, ids.dump() });
	return db::select_one(db, "SELECT * FROM rss_digests WHERE date = ?", { date });
}

}

std::optional<double> Editor::score(double article_id) const {
	const auto [article, interests] = deps_.database.with([&](db::Database& db) { return std::pair(find_article(db, article_id), enabled_interests(db)); });
	if (article.is_null()) return std::nullopt;
	Score result;
	if (interests.empty()) {
		result.status = "skip";
	} else {
		try {
			const std::string reply = deps_.llm.run({ .task = llm::Task::rss_score, .prompt = score_prompt(article, interests), .tools = {}, .timeout_ms = kScoreTimeoutMs });
			if (const std::optional<Judgement> judgement = read_judgement(reply)) {
				result = {
					.status = "done", .value = weighted(*judgement, interests),
					.reason = judgement->reason.empty() ? std::nullopt : std::optional(judgement->reason), .matched = judgement->matched,
				};
			} else {
				result.reason = "AI 応答を解釈できませんでした";
			}
		} catch (const std::exception& error) {
			result.reason = "採点失敗: " + slice_units(error.what(), kMaxErrorUnits);
		}
	}
	deps_.database.with([&](db::Database& db) { save_score(db, article_id, result); });
	return result.value;
}

std::string Editor::page_of(const std::string& url) const {
	if (!net::has_web_scheme(url)) return "";
	try {
		return deps_.fetch_page(url, kPageTimeout);
	} catch (const std::exception& error) {
		if (runtime::is_stopped(deps_.stop)) throw runtime::Stopped{};
		deps_.log.debug(std::string("[rss] could not read the article page, using the feed's own text: ") + error.what());
		return "";
	}
}

std::optional<std::string> Editor::summarize(double article_id) const {
	const Json article = deps_.database.with([&](db::Database& db) { return find_article(db, article_id); });
	if (article.is_null()) return std::nullopt;
	const std::string prompt = summary_prompt(article, page_of(article.at("url").as_string()));
	try {
		std::string summary = read_summary(deps_.llm.run({ .task = llm::Task::rss_summarize, .prompt = prompt, .tools = {}, .timeout_ms = kSummaryTimeoutMs }));
		if (summary.empty()) return std::nullopt;
		deps_.database.with([&](db::Database& db) { save_summary(db, article_id, summary); });
		return summary;
	} catch (const std::exception& error) {
		deps_.log.error(std::string("[rss] summarize failed: ") + error.what());
		return std::nullopt;
	}
}

Json Editor::make_digest() const {
	const auto [articles, interests] = deps_.database.with([](db::Database& db) { return std::pair(list_recent_top(db, kDigestHours, kDigestArticles), enabled_interests(db)); });
	if (articles.items().empty()) return Json();
	const std::string reply = deps_.llm.run({ .task = llm::Task::rss_digest, .prompt = digest_prompt(articles, interests), .tools = {}, .timeout_ms = kDigestTimeoutMs });
	const std::string content = read_digest(reply);
	if (content.empty()) return Json();
	return deps_.database.with([&articles = articles, &content](db::Database& db) { return save_digest(db, content, articles); });
}

Json latest_digest(db::Database& db) {
	return db::select_one(db, "SELECT * FROM rss_digests ORDER BY date DESC LIMIT 1");
}

}
