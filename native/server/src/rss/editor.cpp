// Domain: feed-ingestion
#include "rss/editor.hpp"

#include <algorithm>
#include <exception>
#include <vector>

#include <portus/util.hpp>

#include "chains/number_text.hpp"
#include "db/json_row.hpp"
#include "js/coerce.hpp"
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

const chains::Part kPage{ .name = "page", .is_required = false, .failure = "page-unreachable" };
const chains::Part kSummarize{ .name = "summarize", .failure = "llm-failed", .effect = portus::UnitEffect::committed };
const chains::Part kSelect{ .name = "select", .failure = "storage-failed" };
const chains::Part kCompose{ .name = "compose", .failure = "llm-failed", .after = "select", .effect = portus::UnitEffect::committed };
constexpr const char* kNoMaterial = "no-material";
constexpr const char* kEmptyAnswer = "empty-answer";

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

namespace {

//今日のまとめ。無ければ null
Json digest_of_today(db::Database& db) {
	Json latest = latest_digest(db);
	return latest.at("date").as_string() == js::local_date(portus::now_ms()) ? latest : Json();
}

}

chains::Part score_part(double article_id) {
	return { .name = "score", .key = js::to_string(article_id), .is_required = false, .failure = "llm-failed", .effect = portus::UnitEffect::committed };
}

std::optional<double> Editor::score(double article_id) const {
	std::optional<double> value;
	try {
		(void)deps_.chains.run_here(kScoreLane, js::to_string(article_id), [&](chains::Step& step) { return score_one(article_id, step, value); });
	} catch (const std::exception&) {
		return std::nullopt;		//理由は行に残っている
	}
	return value;
}

void Editor::start_score(double article_id, const chains::WorkPtr& work) const {
	deps_.chains.run_in_background(work, [this, article_id](chains::Step& step) {
		std::optional<double> value;
		return score_one(article_id, step, value);
	});
}

Json Editor::score_one(double article_id, chains::Step& step, std::optional<double>& value) const {
	chains::Part part = score_part(article_id);
	part.is_required = true;
	value = step.run(part, [&](chains::Step& unit) { return score(article_id, unit); });
	return Json::object({ { "id", article_id }, { "score", value ? Json(js::to_string(*value)) : Json() }, { "article", shown_article(article_id) } });
}

Json Editor::shown_article(double article_id) const {
	return chains::numbers_as_text(deps_.database.with([&](db::Database& db) { return find_article(db, article_id); }), { "ai_score" });
}

std::optional<double> Editor::score(double article_id, chains::Step& unit) const {
	const auto [article, interests] = deps_.database.with([&](db::Database& db) { return std::pair(find_article(db, article_id), enabled_interests(db)); });
	if (article.is_null()) throw chains::Failure("not-found", false, "article not found");
	const auto save = [&](const Score& score) { deps_.database.with([&](db::Database& db) { save_score(db, article_id, score); }); };
	const auto show = [&](const Score& score) {
		save(score);
		unit.result(Json::object({ { "score", score.value ? Json(js::to_string(*score.value)) : Json() }, { "matched", score.matched ? Json(*score.matched) : Json() } }));
		return score.value;
	};
	if (interests.empty()) return show({ .status = "skip" });
	std::string reply;
	try {
		reply = deps_.llm.run({ .task = llm::Task::rss_score, .prompt = score_prompt(article, interests), .tools = {}, .timeout_ms = kScoreTimeoutMs, .stop = unit.stop() });
	} catch (const std::exception& error) {
		save({ .reason = "採点失敗: " + slice_units(error.what(), kMaxErrorUnits) });
		throw;
	}
	const std::optional<Judgement> judgement = read_judgement(reply);
	if (!judgement) {
		const std::string problem = "AI 応答を解釈できませんでした";
		save({ .reason = problem });
		throw chains::Failure("unreadable-answer", true, problem);
	}
	return show({
		.status = "done", .value = weighted(*judgement, interests),
		.reason = judgement->reason.empty() ? std::nullopt : std::optional(judgement->reason), .matched = judgement->matched,
	});
}

std::optional<std::string> Editor::summarize(double article_id) const {
	try {
		return deps_.chains.run_here(kSummaryLane, js::to_string(article_id), [&](chains::Step& step) { return summarize_one(article_id, step); }).at("summary").as_string();
	} catch (const std::exception& error) {
		deps_.log.error(std::string("[rss] summarize failed: ") + error.what());
		return std::nullopt;
	}
}

void Editor::start_summary(double article_id, const chains::WorkPtr& work) const {
	deps_.chains.run_in_background(work, [this, article_id](chains::Step& step) { return summarize_one(article_id, step); });
}

Json Editor::summarize_one(double article_id, chains::Step& step) const {
	const std::string summary = summarize(article_id, step);
	return Json::object({ { "id", article_id }, { "summary", summary }, { "article", shown_article(article_id) } });
}

std::string Editor::summarize(double article_id, chains::Step& step) const {
	const Json article = deps_.database.with([&](db::Database& db) { return find_article(db, article_id); });
	if (article.is_null()) throw chains::Failure("not-found", false, "article not found");
	step.plan(kPage);
	step.plan(kSummarize);		//ページが読めなくても始めるので、page を待つ形にはしない
	std::string page;
	const std::optional<std::string> problem = step.attempt(kPage, [&](chains::Step& unit) {
		const std::string& url = article.at("url").as_string();
		if (net::has_web_scheme(url)) page = deps_.fetch_page(url, kPageTimeout, unit.stop());
		unit.result(Json::object({ { "length", page.size() } }));
	});
	if (problem) deps_.log.debug("[rss] could not read the article page, using the feed's own text: " + *problem);
	return step.run(kSummarize, [&](chains::Step& unit) {
		std::string summary = read_summary(deps_.llm.run({ .task = llm::Task::rss_summarize, .prompt = summary_prompt(article, page), .tools = {}, .timeout_ms = kSummaryTimeoutMs, .stop = unit.stop() }));
		if (summary.empty()) throw chains::Failure(kEmptyAnswer, true, "要約の返事が空でした");
		deps_.database.with([&](db::Database& db) { save_summary(db, article_id, summary); });
		unit.result(Json::object({ { "summary", summary } }));
		return summary;
	});
}

Json Editor::make_digest() const {
	try {
		return deps_.chains.run_here(kDigestLane, kDigestTarget, [this](chains::Step& step) { return digest_once(step); }).at("digest");
	} catch (const chains::Failure& failure) {
		if (failure.problem().kind == kNoMaterial || failure.problem().kind == kEmptyAnswer) return Json();
		throw;
	}
}

void Editor::start_digest(const chains::WorkPtr& work) const {
	deps_.chains.run_in_background(work, [this](chains::Step& step) { return digest_once(step); });
}

Json Editor::digest_once(chains::Step& step) const {
	return Json::object({ { "digest", make_digest(step) } });
}

Json Editor::make_digest(chains::Step& step) const {
	step.plan(kSelect);
	step.plan(kCompose);
	const auto [articles, interests] = step.run(kSelect, [&](chains::Step& unit) {
		auto found = deps_.database.with([](db::Database& db) { return std::pair(list_recent_top(db, kDigestHours, kDigestArticles), enabled_interests(db)); });
		if (found.first.items().empty()) throw chains::Failure(kNoMaterial, false, "ダイジェストの素材になる記事がありません");
		Json shown = Json::array();
		for (const Json& article : found.first.items()) {
			const Json& score = article.at("ai_score");
			shown.push_back(Json::object({ { "id", article.at("id") }, { "title", article.at("title") }, { "score", score.is_null() ? Json() : Json(js::to_string(score)) } }));
		}
		unit.result(Json::object({ { "articles", std::move(shown) } }));
		return found;
	});
	return step.run(kCompose, [&, &articles = articles, &interests = interests](chains::Step& unit) {
		const std::string reply = deps_.llm.run({ .task = llm::Task::rss_digest, .prompt = digest_prompt(articles, interests), .tools = {}, .timeout_ms = kDigestTimeoutMs, .stop = unit.stop() });
		const std::string content = read_digest(reply);
		if (content.empty()) throw chains::Failure(kEmptyAnswer, true, "まとめの返事が空でした");
		return deps_.database.with([&](db::Database& db) { return save_digest(db, content, articles); });
	});
}

Json Editor::todays_digest() const {
	Json made = deps_.database.with(digest_of_today);
	return made.is_null() ? make_digest() : made;
}

Json Editor::todays_digest(chains::Step& step) const {
	Json made = deps_.database.with(digest_of_today);
	return made.is_null() ? make_digest(step) : made;
}

Json latest_digest(db::Database& db) {
	return db::select_one(db, "SELECT * FROM rss_digests ORDER BY date DESC LIMIT 1");
}

}
