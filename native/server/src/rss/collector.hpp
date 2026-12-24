// Domain: feed-ingestion
#pragma once
//フィードを取りに行き、新しい記事を採点・要約して知らせる (server/rss/poll.ts)
#include <atomic>
#include <string>
#include <vector>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "push/notice.hpp"
#include "rss/editor.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::rss {

constexpr double kArticlesPerScoring = 40;

struct CollectorDeps {
	db::SharedDatabase& database;
	const Editor& editor;
	push::Notify notify;
	runtime::StopFlag stop;
	portus::Logger log;
};

//1 つのフィードを取った結果
struct FeedVisit {
	double feed_id = 0;
	bool is_ok = false;
	std::size_t found = 0;
	std::vector<double> added;		//足した記事の番号
	std::string error;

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

	//フィードを 1 つ取り、新しい記事を足す。採点はしない
	FeedVisit visit(double feed_id) const;
	//有効なフィードを順に取り、新しい記事があれば採点・要約し、点の高いものを知らせる。重ねて動かさない
	Round visit_all();
	//まだ採点していない記事を、新しいほうから limit 件まで 1 つずつ採点する。戻り値は件数
	std::size_t score_waiting(double limit = kArticlesPerScoring) const;

private:
	[[nodiscard]] Round run_round() const;
	[[nodiscard]] std::size_t summarize_top(double min_score) const;
	[[nodiscard]] std::size_t notify_top() const;

	const CollectorDeps deps_;
	std::atomic<bool> is_running_{ false };
};

}
