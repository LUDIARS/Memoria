// Domain: feed-ingestion
#pragma once
//フィードを取りに行き、新しい記事を採点・要約して知らせる (server/rss/poll.ts)
#include <atomic>
#include <cstddef>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "push/notice.hpp"
#include "rss/editor.hpp"
#include "rss/feeds.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::rss {

constexpr double kArticlesPerScoring = 40;

//フィードの中身を取る。失敗は net::FetchError、停止は runtime::Stopped
using FeedFetcher = std::function<std::string(const std::string& url, const runtime::StopFlag& stop)>;

struct CollectorDeps {
	db::SharedDatabase& database;
	const Editor& editor;
	chains::Ledger& chains;
	push::Notify notify;
	FeedFetcher fetch_feed;		//無ければ、フィードの置き場所へ取りに行く
	runtime::StopFlag stop;
	portus::Logger log;
};

//同時に進める数を数える組。対象は、フィードの番号・kRoundTarget
inline constexpr const char* kFeedLane = "rss-feed";
inline constexpr const char* kRoundLane = "rss-round";
inline constexpr const char* kRescoreLane = "rss-rescore";
inline constexpr const char* kRoundTarget = "all";

//1 つのフィードを取った結果
struct FeedVisit {
	double feed_id = 0;
	bool is_ok = false;
	std::size_t found = 0;
	std::vector<double> added;		//足した記事の番号
	std::string error;
	bool is_unreadable = false;		//取れたが、フィードとして読めなかった

	//{ feedId, ok, total, newCount, newIds, error? }
	[[nodiscard]] portus::Json to_json() const;
};

//全部のフィードを取った結果
struct Round {
	std::size_t feeds = 0;
	std::size_t added = 0;
	std::size_t scored = 0;
	std::size_t summarized = 0;
	std::size_t notified = 0;
	bool is_skipped = false;		//前の回がまだ動いていた

	//{ feeds, newArticles, scored, summarized, notified, skipped? }
	[[nodiscard]] portus::Json to_json() const;
};

//Thread-safety: thread-safe。重ねて呼ばれた visit_all は、待たずに「飛ばした」と返す
class Collector {
public:
	explicit Collector(CollectorDeps deps) : deps_(std::move(deps)) {}

	//今の口と時計から。終わるまで戻らない。
	//フィードを 1 つ取り、新しい記事を足す。採点はしない
	FeedVisit visit(double feed_id) const { return visit(feed_id, deps_.stop); }
	//フィードを 1 つ取り、新しい記事があれば採点する (設定で切っていれば、しない)
	FeedVisit refresh(double feed_id);
	//有効なフィードを 8 本ずつ並べて取り (多ければ、長く取っていないものから 128 本)、新しい記事があれば採点・要約し、点の高いものを知らせる。重ねて動かさない
	Round visit_all();
	//まだ採点していない記事を、新しいほうから limit 件まで 1 つずつ採点する。ほかで採点している記事は飛ばす。戻り値は件数
	std::size_t score_waiting(double limit = kArticlesPerScoring);

	//チェーンで始める。裏で動かす。採点は 4 件ずつ
	//フィードを登録して、取り、採点する
	void start_feed(const NewFeed& feed, const chains::WorkPtr& work);
	void start_refresh(double feed_id, const chains::WorkPtr& work);
	void start_round(const chains::WorkPtr& work);
	//全部の点を消し、新しいほうから 200 件を付け直す
	void start_rescore(const chains::WorkPtr& work);

private:
	struct Scored {
		std::size_t done = 0;
		std::size_t failed = 0;
	};

	[[nodiscard]] FeedVisit visit(double feed_id, const runtime::StopFlag& stop) const;
	//visit の単位を足して取る。取れなければ、単位を失敗にする
	FeedVisit visit_part(const chains::Part& part, double feed_id, chains::Step& step) const;
	[[nodiscard]] portus::Json refresh_one(double feed_id, std::size_t at_once, chains::Step& step, FeedVisit& visit);
	[[nodiscard]] portus::Json collect_all(std::size_t at_once, chains::Step& step, Round& round);
	//前の回が動いていれば、body を呼ばずに false
	bool alone(const std::function<void()>& body);
	Scored score_into(double limit, std::size_t at_once, chains::Step& unit);
	[[nodiscard]] std::size_t summarize_top(double min_score, chains::Step& unit) const;
	[[nodiscard]] std::size_t notify_top() const;
	[[nodiscard]] portus::Json feed_row(double feed_id) const;

	const CollectorDeps deps_;
	std::atomic<bool> is_running_{ false };
	std::mutex mutex_;
	std::set<double> scoring_;		//いま採点している記事
};

}
