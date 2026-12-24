// Domain: feed-ingestion
#pragma once
//画面からすぐ登録できる、代表的なフィードの一覧 (server/rss/sources.ts の FEED_PRESETS)
#include <portus/json.hpp>

namespace memoria::server::rss {

//[{ label, url, kind, category, description }]
[[nodiscard]] portus::Json presets();

}
