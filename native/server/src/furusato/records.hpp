// Domain: furusato-gifts
#pragma once
//年収などの設定・返礼品・気になる品・AI の提案の読み書き。行は { 列名: 値 } の JSON で返し、無ければ null
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::furusato {

//設定は 1 行だけ。無ければ既定の行を作る
[[nodiscard]] portus::Json load_settings(db::Database& db);
//patch にある項目だけを変えて、変えた後の行を返す
[[nodiscard]] portus::Json save_settings(db::Database& db, const portus::Json& patch);

[[nodiscard]] portus::Json list_gifts(db::Database& db, std::optional<double> year);
[[nodiscard]] portus::Json find_gift(db::Database& db, double id);
//gift にある列を書く。year・municipality・product_name・amount_yen が要る
[[nodiscard]] portus::Json insert_gift(db::Database& db, const portus::Json& gift);
[[nodiscard]] portus::Json update_gift(db::Database& db, double id, const portus::Json& patch);
void delete_gift(db::Database& db, double id);
[[nodiscard]] double donated_in(db::Database& db, double year);
//[2026, 2025]
[[nodiscard]] portus::Json years_with_gifts(db::Database& db);

[[nodiscard]] portus::Json list_bookmarks(db::Database& db, const std::optional<std::string>& status);
[[nodiscard]] portus::Json find_bookmark(db::Database& db, double id);
//見ている途中の同じ URL があれば、足さずにそれを返す (拡張から続けて押されても増えない)
[[nodiscard]] portus::Json insert_bookmark(db::Database& db, const portus::Json& bookmark);
[[nodiscard]] portus::Json update_bookmark(db::Database& db, double id, const portus::Json& patch);
void delete_bookmark(db::Database& db, double id);

[[nodiscard]] portus::Json save_suggestion(db::Database& db, double year, const std::string& body);
[[nodiscard]] portus::Json latest_suggestion(db::Database& db, double year);

}
