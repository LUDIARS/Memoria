// Domain: memo-and-diary
#pragma once
//日記の外部節 (diary_sections): ほかのサービスが、その日の日記に書き込む節。作り直しやメモとは別に持つ
#include <string>
#include <string_view>
#include <variant>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

struct Section {
	std::string title;
	std::string markdown;
};

//英小文字・数字・ハイフンで 64 文字まで
[[nodiscard]] bool is_section_source(std::string_view source);

//本文を確かめる。受け付けられなければ理由の文
[[nodiscard]] std::variant<Section, std::string> read_section(const portus::Json& body);

[[nodiscard]] portus::Json list_sections(db::Database& db, const std::string& date);
//無ければ null
[[nodiscard]] portus::Json find_section(db::Database& db, const std::string& date, const std::string& source);
//同じ日・同じ書き手のものを置き換えて、書いた行を返す
[[nodiscard]] portus::Json put_section(db::Database& db, const std::string& date, const std::string& source, const Section& section);
//消したら true
bool remove_section(db::Database& db, const std::string& date, const std::string& source);
void remove_sections(db::Database& db, const std::string& date);

}
