// Domain: feed-ingestion
#include "rss/collector.hpp"

#include <algorithm>
#include <exception>

#include "rss/articles.hpp"
#include "rss/feed_settings.hpp"
#include "rss/feeds.hpp"
#include "rss/fetch_feed.hpp"
#include "rss/parse_feed.hpp"
#include "rss/text.hpp"

namespace memoria::server::rss {

using portus::Json;

namespace {

constexpr double kArticlesToSummarize = 5;
constexpr double kArticlesToNotify = 5;
constexpr std::size_t kTitlesInNotice = 3;
constexpr std::size_t kNoticeTitleUnits = 50;
//要約は、知らせるほどではないが近い点のものまで作る
constexpr double kSummaryScoreMargin = 0.15;
constexpr double kMinSummaryScore = 0.5;

push::Notice notice_of(const Json& articles) {
	const std::size_t count = articles.items().size();
	push::Notice notice{ .title = "📡 あなた好みの記事が見つかりました", .body = {}, .tag = "memoria-rss-discover", .url = "/?tab=rss" };
	for (std::size_t i = 0; i < std::min(count, kTitlesInNotice); ++i) {
		notice.body += (i == 0 ? "・" : "\n・") + slice_units(articles.items()[i].at("title").as_string(), kNoticeTitleUnits);
	}
	if (count > kTitlesInNotice) notice.body += "\n…他 " + std::to_string(count - kTitlesInNotice) + " 件";
	return notice;
}

}

Json FeedVisit::to_json() const {
	Json ids = Json::array();
	for (const double id : added) ids.push_back(id);
	Json json = Json::object({ { "feedId", feed_id }, { "ok", is_ok }, { "total", found }, { "newCount", added.size() }, { "newIds", std::move(ids) } });
	if (!is_ok) json.set("error", error);
	return json;
}

Json Round::to_json() const {
	Json json = Json::object({ { "feeds", feeds }, { "newArticles", added }, { "scored", scored }, { "summarized", summarized }, { "notified", notified } });
	if (is_skipped) json.set("skipped", true);
	return json;
}

FeedVisit Collector::visit(double feed_id) const {
	FeedVisit result;
	result.feed_id = feed_id;
	const Json feed = deps_.database.with([&](db::Database& db) { return find_feed(db, feed_id); });
	if (feed.is_null()) {
		result.error = "feed not found";
		return result;
	}
	try {
		const ParsedFeed parsed = parse_feed(fetch_feed(feed.at("url").as_string(), kFeedTimeout, deps_.stop));
		result.added = deps_.database.with([&](db::Database& db) { return save_fetched(db, feed_id, parsed); });
		result.found = parsed.articles.size();
		result.is_ok = true;
	} catch (const std::exception& error) {
		result.error = error.what();
		deps_.database.with([&](db::Database& db) { save_failure(db, feed_id, result.error); });
	}
	return result;
}

Round Collector::visit_all() {
	if (is_running_.exchange(true)) {
		Round skipped;
		skipped.is_skipped = true;
		return skipped;
	}
	struct Finish {
		std::atomic<bool>& is_running;
		~Finish() { is_running = false; }
	} const finish{ is_running_ };
	return run_round();
}

Round Collector::run_round() const {
	const auto [settings, ids] = deps_.database.with([](db::Database& db) { return std::pair(feed_settings(db), enabled_feed_ids(db)); });
	Round round;
	round.feeds = ids.size();
	for (const double id : ids) round.added += visit(id).added.size();
	if (round.added > 0 && settings.auto_score) round.scored = score_waiting();
	if (round.added > 0 && settings.auto_summarize) round.summarized = summarize_top(std::max(kMinSummaryScore, settings.min_score_to_notify - kSummaryScoreMargin));
	round.notified = notify_top();
	return round;
}

std::size_t Collector::score_waiting(double limit) const {
	const std::vector<double> ids = deps_.database.with([&](db::Database& db) { return unscored_ids(db, limit); });
	for (const double id : ids) (void)deps_.editor.score(id);
	return ids.size();
}

std::size_t Collector::summarize_top(double min_score) const {
	const std::vector<double> ids = deps_.database.with([&](db::Database& db) { return unsummarized_ids(db, min_score, kArticlesToSummarize); });
	for (const double id : ids) (void)deps_.editor.summarize(id);
	return ids.size();
}

std::size_t Collector::notify_top() const {
	const Json articles = deps_.database.with([](db::Database& db) {
		const FeedSettings settings = feed_settings(db);
		return settings.notify_enabled ? list_to_notify(db, settings.min_score_to_notify, kArticlesToNotify) : Json::array();
	});
	if (articles.items().empty()) return 0;
	deps_.notify(notice_of(articles));
	deps_.database.with([&](db::Database& db) {
		for (const Json& article : articles.items()) mark_notified(db, article.at("id").as_number());
	});
	return articles.items().size();
}

}
