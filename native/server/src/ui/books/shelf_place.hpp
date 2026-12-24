// Domain: web-frontend
#pragma once
//本棚で選んでいるもの。番地のクエリと行き来する
#include <cstddef>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::book_screen {

inline constexpr const char* kPath = "/ui/books";
inline constexpr const char* kApi = "/api/books";
//本を足す・評価を変える・消すと変わる場所
inline constexpr std::string_view kShelfParts = "book-shelf book-releases";

struct ShelfPlace {
	std::string words;
	bool shows_all = false;		//評価の低い本も出す
	std::size_t offset = 0;

	[[nodiscard]] static ShelfPlace read(const Visit& visit);
	[[nodiscard]] std::string address(std::size_t from) const;
};

}
