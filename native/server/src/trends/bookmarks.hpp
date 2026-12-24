// Domain: usage-trends
#pragma once
//ブックマークの傾向: 分類・保存と閲覧の数・よく開くサイト
#include <cstdint>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::trends {

//全部の期間の分類 (数の多い順)
[[nodiscard]] portus::Json all_categories(db::Database& db);
//直近 days 日に保存したものの分類 (上位 12)
[[nodiscard]] portus::Json top_categories(db::Database& db, double days);
//直近 days 日と、その前の同じ長さの期間との差 (差の大きい順に 8 つ)
[[nodiscard]] portus::Json category_changes(db::Database& db, double days);

//日ごとの保存と閲覧の数。何も無い日も 0 で入る
[[nodiscard]] portus::Json timeline(db::Database& db, double days, std::int64_t now_ms);

//よく開いたブックマークのドメイン (上位 12)
[[nodiscard]] portus::Json opened_domains(db::Database& db, double days);

}
