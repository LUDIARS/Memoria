// Domain: feed-ingestion
#pragma once
///api/rss/* (server/routes/rss.ts)
#include <functional>
#include <string>

#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "rss/background.hpp"
#include "rss/collector.hpp"
#include "rss/editor.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::rss {

//今日のまとめを Discord へ投稿した結果
struct DiscordPost {
	bool is_ok = false;
	std::string reason;		//空なら、理由は分からない
};

struct RouteDeps {
	db::SharedDatabase& database;
	Collector& collector;
	const Editor& editor;
	Background& background;
	runtime::StopFlag stop;
	std::function<DiscordPost()> post_to_discord;
};

//フィード・設定・取り直し
[[nodiscard]] http::Routes feed_routes(const RouteDeps& deps);
//記事・まとめ・興味テーマ
[[nodiscard]] http::Routes article_routes(const RouteDeps& deps);

}
