// Domain: web-frontend
#pragma once
//一覧の見ている場所 (分類・並び・検索・何件目から・開いているもの)。番地のクエリと行き来する
#include <cstddef>
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::bookmark_screen {

inline constexpr const char* kPath = "/ui/database/bookmarks";
inline constexpr std::size_t kPageSize = 50;

struct ListPlace {
	std::string category;
	std::string sort;
	std::string search;
	std::size_t offset = 0;
	std::string opened;			//詳細を開いているブックマークの番号。無ければ空

	[[nodiscard]] static ListPlace read(const Visit& visit);
	//この場所を開く番地
	[[nodiscard]] std::string address() const;
	//同じ並びを読む API の番地
	[[nodiscard]] std::string api_address() const;

	[[nodiscard]] ListPlace with_category(std::string name) const;		//先頭のページから
	[[nodiscard]] ListPlace with_offset(std::size_t from) const;
	[[nodiscard]] ListPlace with_opened(std::string id) const;
};

}
