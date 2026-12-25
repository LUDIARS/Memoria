// Domain: browsing-history
#pragma once
//閲覧の記録の表 (page_visits = URL ごとの回数、visit_events = 1 回ごと)
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::browsing {

//拡張が知らせてきた 1 回の閲覧
void record(db::Database& db, const std::string& url, const std::optional<std::string>& title);

//ブックマークしていないページ (新しい順)。since は UTC の時刻の文字列。無ければ、この PC の時間帯の今日
[[nodiscard]] portus::Json unsaved(db::Database& db, const std::optional<std::string>& since);
//今日の分の数
[[nodiscard]] std::int64_t count_unsaved_today(db::Database& db);
//直近 days 日の、ブックマークしていないページ (新しい順)
[[nodiscard]] portus::Json recent_unsaved(db::Database& db, double days);
[[nodiscard]] std::vector<std::string> bookmarked_urls(db::Database& db);

std::int64_t remove(db::Database& db, const std::vector<std::string>& urls);		//消えた数

//いちばん新しい閲覧の時刻 (表に入っているままの文字列)
[[nodiscard]] std::optional<std::string> last_event_time(db::Database& db);

}
