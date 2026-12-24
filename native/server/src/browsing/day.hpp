// Domain: browsing-history
#pragma once
//作業ログの「ブラウジング」: 1 日 (この PC の時間帯) に見たページの集計。date は "2026-01-02"
//  page_visits は最後に見た時刻しか持たないので、同じ URL は最後に見た日にだけ出る
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::browsing {

//見たページと、ブックマーク済みかどうか (新しい順)
[[nodiscard]] portus::Json pages_on(db::Database& db, const std::string& date, double limit);
//見直したブックマーク (回数の多い順)
[[nodiscard]] portus::Json revisited_bookmarks_on(db::Database& db, const std::string& date, double limit);
//ドメインごとの { domain, pages, visits }
[[nodiscard]] portus::Json top_domains_on(db::Database& db, const std::string& date, double limit);
//{ pages, visits }
[[nodiscard]] portus::Json totals_on(db::Database& db, const std::string& date);

}
