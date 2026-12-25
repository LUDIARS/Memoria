// Domain: web-frontend
#pragma once
//portus/markup.hpp を画面で使う入り口。画面のファイルは、必ずこちらを読み込む。
#include <array>
#include <cstddef>
#include <string_view>

#include <portus/markup.hpp>

//値の無いひな形 (html("<hr>")) では、Portus の中の「値を順に入れる変数」が使われないまま余り、警告で止まる。
//警告は消せない決まりなので (§C9.4)、値の無い形だけを、その変数を持たない形で書いておく。調べ方は元と同じ
template <>
struct portus::markup::Template<> {
	template <std::size_t Size>
	consteval Template(const char (&text)[Size]) : source(text, Size - 1) {
		std::array<detail::Place, 0> places{};
		if (const char* wrong = detail::Reader<0>(source, places).read()) throw wrong;
	}
	std::string_view source;
};

template <>
inline portus::markup::Html portus::markup::html<>(Template<> source) {
	Html made;
	made.text_ = source.source;
	return made;
}

namespace memoria::server::ui {

using portus::markup::Flag;
using portus::markup::Html;
using portus::markup::html;
using portus::markup::Link;

using portus::markup::checked;
using portus::markup::disabled;
using portus::markup::hidden;
using portus::markup::open;
using portus::markup::selected;

}
