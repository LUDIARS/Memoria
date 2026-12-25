// Domain: feed-ingestion
#pragma once
//取り込んだ記事の行 (server/rss/store.ts の articles の分)
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::rss {

struct ArticleFilter {
	std::optional<double> feed_id;
	std::optional<std::string> category;
	std::optional<std::string> kind;
	std::optional<double> min_score;
	bool is_unread_only = false;
	bool is_starred_only = false;
	bool is_by_score = false;		//点の高い順 (まだ採点していないものは最後)。false なら公開の新しい順
	double limit = 50;
	double offset = 0;
};

//ここから下の一覧の行には、feed_title・feed_kind・feed_category が付く
[[nodiscard]] portus::Json list_articles(db::Database& db, const ArticleFilter& filter);
//hours 時間以内に公開された (日時が無ければ取り込んだ) 記事を、点の高い順に
[[nodiscard]] portus::Json list_recent_top(db::Database& db, double hours, double limit);
//minutes 分以内に取り込んだ記事を、新しい順に
[[nodiscard]] portus::Json list_fetched_within(db::Database& db, double minutes, double limit);
//点が min_score 以上で、まだ知らせも読まれもしていないもの
[[nodiscard]] portus::Json list_to_notify(db::Database& db, double min_score, double limit);

//無ければ null
[[nodiscard]] portus::Json find_article(db::Database& db, double id);
//まだ採点していない記事の番号。新しい順
[[nodiscard]] std::vector<double> unscored_ids(db::Database& db, double limit);
//点が min_score 以上で、まだ要約していない記事の番号
[[nodiscard]] std::vector<double> unsummarized_ids(db::Database& db, double min_score, double limit);

struct Score {
	const char* status = "error";		//"done"・"skip" (関心のテーマが無い)・"error"
	std::optional<double> value = {};
	std::optional<std::string> reason = {};
	std::optional<std::string> matched = {};
};
void save_score(db::Database& db, double id, const Score& score);
void save_summary(db::Database& db, double id, const std::string& summary);
void mark_read(db::Database& db, double id, bool is_read);
void mark_starred(db::Database& db, double id, bool is_starred);
void mark_notified(db::Database& db, double id);
//採点の済んだ記事を、すべて採点し直す側へ戻す。戻り値はその数
std::size_t reset_scores(db::Database& db);

}
