// Domain: feed-ingestion
#pragma once
//登録したフィードの行 (server/rss/store.ts の feeds の分)
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "rss/parse_feed.hpp"

namespace memoria::server::rss {

//新しい順。article_count と unread_count が付く
[[nodiscard]] portus::Json list_feeds(db::Database& db);
//無ければ null
[[nodiscard]] portus::Json find_feed(db::Database& db, double id);
[[nodiscard]] bool is_registered(db::Database& db, const std::string& url);
//有効なフィードの番号。limit より多ければ、長く取っていないものから選ぶ。番号の順
[[nodiscard]] std::vector<double> enabled_feed_ids(db::Database& db, double limit);

struct NewFeed {
	std::string url;
	std::string kind;
	std::optional<std::string> category;
};
//もう登録されていれば nullopt
std::optional<double> add_feed(db::Database& db, const NewFeed& feed);

//無いものは変えない
struct FeedPatch {
	std::optional<bool> enabled;
	std::optional<std::string> category;
	std::optional<std::string> title;
};
void update_feed(db::Database& db, double id, const FeedPatch& patch);
bool remove_feed(db::Database& db, double id);

//取れた記事のうち、まだ無いものを足し、フィードの行に取れたことを残す。戻り値は足した記事の番号
std::vector<double> save_fetched(db::Database& db, double id, const ParsedFeed& feed);
void save_failure(db::Database& db, double id, const std::string& error);

}
