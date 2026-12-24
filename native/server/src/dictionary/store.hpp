// Domain: memo-and-diary
#pragma once
//用語の辞書 (dictionary_entries と、語の出どころの dictionary_links)
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::dictionary {

//新しく直した順。search は語・説明・覚え書きの部分一致。1 件ごとに出どころの数 link_count が付く
[[nodiscard]] portus::Json list(db::Database& db, const std::string& search);
//1 件と、その出どころ links。無ければ null
[[nodiscard]] portus::Json find(db::Database& db, double id);
[[nodiscard]] std::optional<std::int64_t> find_by_term(db::Database& db, std::string_view term);

//definition・notes は文字列だけを受け、それ以外は空のままにする
std::int64_t insert(db::Database& db, const std::string& term, const portus::Json& definition, const portus::Json& notes);
//文字列 (definition と notes は null も) で来た項目だけを書く。1 つも無ければ何もしない
void update(db::Database& db, double id, const portus::Json& changes);
void remove(db::Database& db, double id);

struct Link {
	std::string source_kind;	//"cloud"・"dig"・"bookmark"
	double source_id = 0;
};
void add_link(db::Database& db, double entry_id, const Link& link);
void remove_link(db::Database& db, double entry_id, const Link& link);

}
