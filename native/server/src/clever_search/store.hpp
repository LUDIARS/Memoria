// Domain: clever-search
#pragma once
//横断検索の写し (clever_search_sources) を引く所と、作った報告の控え (clever_search_reports)
#include <cstdint>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::clever_search {

//当たった記録の行。どの言葉も 3 文字以上なら全文検索で近い順、短い言葉があれば部分一致で新しい順
[[nodiscard]] portus::Json search_documents(db::Database& db, const std::string& normalized_query);

//同じ言葉で最後に作ったもの。無ければ null
[[nodiscard]] portus::Json latest_report(db::Database& db, const std::string& normalized_query);
[[nodiscard]] portus::Json find_report(db::Database& db, double id);
//新しい順。報告の中身は含まない
[[nodiscard]] portus::Json list_reports(db::Database& db, double limit);
std::int64_t save_report(db::Database& db, const portus::Json& report);

//行に入っている報告を読む。形の違うものは std::runtime_error
[[nodiscard]] portus::Json parse_report(const portus::Json& row);

}
