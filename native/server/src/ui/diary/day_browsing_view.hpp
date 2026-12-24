// Domain: web-frontend
#pragma once
//1 日の材料のうち、見たもの: 時間帯・ドメイン・しおり・ディグ
#include <cstddef>
#include <string>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

inline constexpr std::size_t kSavedPageSize = 20;		//しおりとディグの、1 度に足す数

enum class BookmarkList {
	created,
	accessed,
};

//metrics は 1 日の集計 (/api/diary/{date} の live_metrics)
[[nodiscard]] Html browsing_view(const std::string& date, const portus::Json& metrics);

//続きの分も同じ形で出す。全部が 1 度に収まっていれば、件数は出さない。offset は、いま何件目からか
[[nodiscard]] Html bookmark_list(BookmarkList kind, const std::string& date, const portus::Json& items, std::size_t offset, std::size_t total);
[[nodiscard]] Html dig_list(const std::string& date, const portus::Json& items, std::size_t offset, std::size_t total);

}
