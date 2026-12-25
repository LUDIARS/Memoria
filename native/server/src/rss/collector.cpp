// Domain: feed-ingestion
#include "rss/collector.hpp"

#include <algorithm>
#include <exception>
#include <iterator>
#include <numeric>
#include <optional>
#include <utility>

#include "chains/side_by_side.hpp"
#include "js/coerce.hpp"
#include "rss/articles.hpp"
#include "rss/feed_settings.hpp"
#include "rss/fetch_feed.hpp"
#include "rss/parse_feed.hpp"
#include "rss/text.hpp"

namespace memoria::server::rss {

using portus::Json;

namespace {

constexpr double kMostFeeds = 128;
constexpr std::size_t kFeedsAtOnce = 8;
constexpr std::size_t kScoresAtOnce = 4;
constexpr double kArticlesPerRescoring = 200;
constexpr double kArticlesToSummarize = 5;
constexpr double kArticlesToNotify = 5;
constexpr std::size_t kTitlesInNotice = 3;
constexpr std::size_t kNoticeTitleUnits = 50;
//要約は、知らせるほどではないが近い点のものまで作る
constexpr double kSummaryScoreMargin = 0.15;
constexpr double kMinSummaryScore = 0.5;

constexpr const char* kScoring = "scoring";

const chains::Part kSave{ .name = "save", .failure = "storage-failed", .effect = portus::UnitEffect::committed };
const chains::Part kReset{ .name = "reset", .failure = "storage-failed", .effect = portus::UnitEffect::committed };
const chains::Part kCollect{ .name = "collect", .failure = "storage-failed", .effect = portus::UnitEffect::committed };

//採点・要約・知らせの束。子をまとめるだけで、失敗しても、取れた記事は残る
chains::Part later_part(const char* name, const std::string& after) {
	return { .name = name, .is_required = false, .failure = "storage-failed", .after = after, .effect = portus::UnitEffect::committed };
}

chains::Part visit_part_of(double feed_id, bool is_required) {
	return { .name = "visit", .key = js::to_string(feed_id), .is_required = is_required, .failure = "storage-failed", .effect = portus::UnitEffect::committed };
}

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

//---- フィード 1 つ

FeedVisit Collector::visit(double feed_id, const runtime::StopFlag& stop) const {
	FeedVisit result;
	result.feed_id = feed_id;
	const Json feed = feed_row(feed_id);
	if (feed.is_null()) {
		result.error = "feed not found";
		return result;
	}
	try {
		const std::string& url = feed.at("url").as_string();
		const std::string body = deps_.fetch_feed ? deps_.fetch_feed(url, stop) : fetch_feed(url, kFeedTimeout, stop);
		result.is_unreadable = true;
		const ParsedFeed parsed = parse_feed(body);
		result.is_unreadable = false;
		result.added = deps_.database.with([&](db::Database& db) { return save_fetched(db, feed_id, parsed); });
		result.found = parsed.articles.size();
		result.is_ok = true;
	} catch (const std::exception& error) {
		result.error = error.what();
		deps_.database.with([&](db::Database& db) { save_failure(db, feed_id, result.error); });
	}
	return result;
}

FeedVisit Collector::visit_part(const chains::Part& part, double feed_id, chains::Step& step) const {
	FeedVisit visited;
	try {
		step.run(part, [&](chains::Step& unit) {
			visited = visit(feed_id, unit.stop());
			if (!visited.is_ok) throw chains::Failure(visited.is_unreadable ? "feed-unreadable" : "feed-unreachable", !visited.is_unreadable, visited.error);
			const Json shown = visited.to_json();
			unit.result(Json::object({ { "total", shown.at("total") }, { "newCount", shown.at("newCount") }, { "newIds", shown.at("newIds") } }));
		});
	} catch (const chains::Failure&) {
		if (part.is_required) throw;		//任意なら、理由は visited と行に残っている
	}
	return visited;
}

Json Collector::feed_row(double feed_id) const {
	return deps_.database.with([&](db::Database& db) { return find_feed(db, feed_id); });
}

Json Collector::refresh_one(double feed_id, std::size_t at_once, chains::Step& step, FeedVisit& visited) {
	const chains::Part visiting = visit_part_of(feed_id, true);
	const chains::Part scoring = later_part(kScoring, visiting.name);
	step.plan(visiting);
	step.plan(scoring);
	try {
		visited = visit_part(visiting, feed_id, step);
	} catch (const chains::Failure& failure) {
		visited.feed_id = feed_id;
		visited.error = failure.what();
		throw;
	}
	if (!visited.added.empty() && deps_.database.with(feed_settings).auto_score) {
		step.run(scoring, [&](chains::Step& unit) { (void)score_into(kArticlesPerScoring, at_once, unit); });
	}
	Json data = visited.to_json();
	data.set("feed", feed_row(feed_id));
	return data;
}

void Collector::visit_first(double feed_id) {
	try {
		(void)deps_.chains.run_here(kFeedLane, js::to_string(feed_id), [&](chains::Step& step) {
			(void)visit_part(visit_part_of(feed_id, true), feed_id, step);
			return Json::object({ { "feed", feed_row(feed_id) } });
		});
	} catch (const chains::Failure&) {
		//理由は行にある
	}
}

FeedVisit Collector::refresh(double feed_id) {
	FeedVisit visited;
	try {
		(void)deps_.chains.run_here(kFeedLane, js::to_string(feed_id), [&](chains::Step& step) { return refresh_one(feed_id, 1, step, visited); });
	} catch (const chains::Failure&) {
		//取れなかったことは visited にある
	}
	return visited;
}

void Collector::start_refresh(double feed_id, const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this, feed_id](chains::Step& step) {
		FeedVisit visited;
		return refresh_one(feed_id, kScoresAtOnce, step, visited);
	});
}

void Collector::start_feed(const NewFeed& feed, const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this, feed](chains::Step& step) {
		chains::Part visiting{ .name = "visit", .is_required = false, .failure = "storage-failed", .after = kSave.name, .effect = portus::UnitEffect::committed };
		const chains::Part scoring = later_part(kScoring, visiting.name);
		step.plan(kSave);
		step.plan(visiting);
		step.plan(scoring);
		const double feed_id = step.run(kSave, [&](chains::Step& unit) {
			const std::optional<double> id = deps_.database.with([&](db::Database& db) { return add_feed(db, feed); });
			if (!id) throw chains::Failure("duplicate", false, "already registered");
			unit.result(Json::object({ { "feed", feed_row(*id) } }));
			return *id;
		});
		if (visit_part(visiting, feed_id, step).is_ok) step.run(scoring, [&](chains::Step& unit) { (void)score_into(kArticlesPerScoring, kScoresAtOnce, unit); });
		return Json::object({ { "feed", feed_row(feed_id) } });
	});
}

//---- 全部のフィード

bool Collector::alone(const std::function<void()>& body) {
	if (is_running_.exchange(true)) return false;
	struct Finish {
		std::atomic<bool>& is_running;
		~Finish() { is_running = false; }
	} const finish{ is_running_ };
	body();
	return true;
}

Round Collector::visit_all() {
	Round round;
	round.is_skipped = !alone([&] {
		(void)deps_.chains.run_here(kRoundLane, kRoundTarget, [&](chains::Step& step) { return collect_all(1, step, round); });
	});
	return round;
}

void Collector::start_round(const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this](chains::Step& step) {
		Round round;
		Json data;
		if (!alone([&] { data = collect_all(kScoresAtOnce, step, round); })) throw chains::Failure("already-running", true, "another round is running");
		return data;
	});
}

Json Collector::collect_all(std::size_t at_once, chains::Step& step, Round& round) {
	const auto [settings, ids] = deps_.database.with([](db::Database& db) { return std::pair(feed_settings(db), enabled_feed_ids(db, kMostFeeds)); });
	//切ってある段は作らない
	std::vector<chains::Part> later;
	const auto add = [&](bool is_on, const char* name) {
		if (is_on) later.push_back(later_part(name, later.empty() ? kCollect.name : later.back().name));
	};
	add(settings.auto_score, kScoring);
	add(settings.auto_summarize, "summarizing");
	add(settings.notify_enabled, "notify");
	step.plan(kCollect);
	for (const chains::Part& part : later) step.plan(part);

	round.feeds = ids.size();
	step.run(kCollect, [&, &ids = ids](chains::Step& unit) {
		for (const double id : ids) unit.plan(visit_part_of(id, false));
		std::vector<std::size_t> added(ids.size());
		chains::side_by_side(ids.size(), kFeedsAtOnce, [&](std::size_t i) { added[i] = visit_part(visit_part_of(ids[i], false), ids[i], unit).added.size(); });
		round.added = std::accumulate(added.begin(), added.end(), std::size_t{ 0 });
	});
	for (const chains::Part& part : later) {
		step.run(part, [&, &settings = settings](chains::Step& unit) {
			if (part.name == "notify") {
				round.notified = notify_top();
				unit.result(Json::object({ { "notified", round.notified } }));
			} else if (round.added == 0) {
				return;		//新しい記事が無ければ、残っているものも次の回に回す
			} else if (part.name == kScoring) {
				const Scored scored = score_into(kArticlesPerScoring, at_once, unit);
				round.scored = scored.done + scored.failed;
			} else {
				round.summarized = summarize_top(std::max(kMinSummaryScore, settings.min_score_to_notify - kSummaryScoreMargin), unit);
			}
		});
	}
	return round.to_json();
}

//---- 採点と要約

std::size_t Collector::score_waiting(double limit) {
	Scored scored;
	(void)deps_.chains.run_here("rss-waiting", "", [&](chains::Step& step) {
		scored = score_into(limit, 1, step);
		return Json();
	});
	return scored.done + scored.failed;
}

Collector::Scored Collector::score_into(double limit, std::size_t at_once, chains::Step& unit) {
	const std::vector<double> waiting = deps_.database.with([&](db::Database& db) { return unscored_ids(db, limit); });
	std::vector<double> ids;
	{
		const std::lock_guard lock(mutex_);
		std::ranges::copy_if(waiting, std::back_inserter(ids), [&](double id) { return scoring_.insert(id).second; });
	}
	struct Release {
		Collector& collector;
		const std::vector<double>& ids;
		~Release() {
			const std::lock_guard lock(collector.mutex_);
			for (const double id : ids) collector.scoring_.erase(id);
		}
	} const release{ *this, ids };
	for (const double id : ids) unit.plan(score_part(id));
	std::atomic<std::size_t> failed = 0;
	chains::side_by_side(ids.size(), at_once, [&](std::size_t i) {
		if (unit.attempt(score_part(ids[i]), [&](chains::Step& one) { (void)deps_.editor.score(ids[i], one); })) ++failed;
	});
	return { ids.size() - failed, failed };
}

void Collector::start_rescore(const chains::WorkPtr& work) {
	deps_.chains.run_in_background(work, [this](chains::Step& step) {
		const chains::Part scoring = later_part(kScoring, kReset.name);
		step.plan(kReset);
		step.plan(scoring);
		step.run(kReset, [&](chains::Step& unit) { unit.result(Json::object({ { "articles", deps_.database.with(reset_scores) } })); });
		const Scored scored = step.run(scoring, [&](chains::Step& unit) { return score_into(kArticlesPerRescoring, kScoresAtOnce, unit); });
		return Json::object({ { "scored", scored.done }, { "failed", scored.failed } });
	});
}

std::size_t Collector::summarize_top(double min_score, chains::Step& unit) const {
	const std::vector<double> ids = deps_.database.with([&](db::Database& db) { return unsummarized_ids(db, min_score, kArticlesToSummarize); });
	const auto part_of = [](double id) { return chains::Part{ .name = "article", .key = js::to_string(id), .effect = portus::UnitEffect::committed }; };
	for (const double id : ids) {
		chains::Part part = part_of(id);
		part.is_required = false;
		unit.plan(part);
	}
	for (const double id : ids) {
		const std::optional<std::string> problem = unit.attempt(part_of(id), [&](chains::Step& one) { (void)deps_.editor.summarize(id, one); });
		if (problem) deps_.log.error("[rss] summarize failed: " + *problem);
	}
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
