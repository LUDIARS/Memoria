// Domain: books
#pragma once
//画面から届いた本の形を確かめる。間違いの知らせ方は Node 版と同じ
#include <portus/json.hpp>

namespace memoria::server::books {

struct CheckedBook {
	portus::Json book;			//前後の空白を除き、知らない項目を落としたもの。書かれていない項目は無いまま。issues が空のときだけ使う
	portus::Json issues;		//[{ code, path, message, … }]
};

[[nodiscard]] CheckedBook check_new_book(const portus::Json& written);
//直すとき。題名も省け、source は受け取らない
[[nodiscard]] CheckedBook check_book_patch(const portus::Json& written);

}
