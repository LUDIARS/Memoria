// Domain: native-foundation
#pragma once
//ページから、よく使う所だけを読む
#include <string>
#include <string_view>

#include "html/document.hpp"

namespace memoria::server::html {

struct MetaKey {
	std::string_view attribute;		//"property" か "name"
	std::string_view value;
};

//最初の <meta attribute="value" content="…"> の content。無ければ空
[[nodiscard]] std::string meta_content(const Document& page, const MetaKey& key);

//<title> の中。空白は 1 つにまとめる
[[nodiscard]] std::string title_text(const Document& page);

//画面に出る文字だけをつないだもの。<script> <style> <noscript> <svg> <iframe> <link> <meta> は中身ごと除く。空白はそのまま
[[nodiscard]] std::string visible_text(const Document& page);

}
