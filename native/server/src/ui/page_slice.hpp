// Domain: web-frontend
#pragma once
//API が全部を返す一覧を、画面では少しずつ出す (続きは parts の more_bar)
#include <algorithm>
#include <charconv>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::ui {

//番地の offset。読めなければ 0
[[nodiscard]] inline std::size_t offset_of(std::string_view text) {
	std::size_t value = 0;
	const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
	return error == std::errc{} && end == text.data() + text.size() ? value : 0;
}

struct Slice {
	std::vector<portus::Json> items;
	std::size_t end = 0;		//ここまで出した
	std::size_t total = 0;
};

[[nodiscard]] inline Slice slice_of(const portus::Json& all, std::size_t offset, std::size_t size) {
	const auto& items = all.items();
	const std::size_t from = std::min(offset, items.size());
	const std::size_t end = from + std::min(size, items.size() - from);
	return { { items.begin() + static_cast<std::ptrdiff_t>(from), items.begin() + static_cast<std::ptrdiff_t>(end) }, end, items.size() };
}

}
