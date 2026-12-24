// Domain: memo-and-diary
#pragma once
//1 日に保存した・開いたしおりと、その日のディグ
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

struct ListPage {
	double limit = 0;
	double offset = 0;
};

//{ created, accessed, created_total, accessed_total }。page が無ければ全部
[[nodiscard]] portus::Json bookmarks_on(db::Database& db, const std::string& date, const std::optional<ListPage>& page);

//その日のディグの行。result (result_json を読んだもの) を足してある
[[nodiscard]] portus::Json digs_on(db::Database& db, const std::string& date);

//日記の材料としての 1 件: 要約と情報源を短く切る
[[nodiscard]] portus::Json dig_material(const portus::Json& dig);

//一覧の 1 件 (/api/diary/:date/digs)。情報源の url と title が無ければ、そのキーを出さない
[[nodiscard]] portus::Json dig_list_item(const portus::Json& dig);

}
