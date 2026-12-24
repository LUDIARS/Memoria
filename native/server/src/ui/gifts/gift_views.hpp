// Domain: web-frontend
#pragma once
//ふるさと納税: 1 年のまとめと、返礼品・気になる品・提案・年収の枠
#include <cstddef>
#include <string>

#include <portus/json.hpp>

#include "ui/gifts/gift_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::gift_screen {

[[nodiscard]] std::string yen(const portus::Json& amount);

//summary は GET /summary。見方の切り替えも付ける
[[nodiscard]] Html summary_panel(const portus::Json& summary, const GiftPlace& place);
//gifts は GET /gifts の "gifts"、donations は GET /api/plugins/furusato-nozei/trends の "points"
[[nodiscard]] Html gifts_panel(const portus::Json& gifts, const portus::Json& donations, const GiftPlace& place);
//wishes は GET /bookmarks の "bookmarks"
[[nodiscard]] Html wishes_panel(const portus::Json& wishes, const GiftPlace& place, std::size_t offset);
//suggestion は GET /suggestions/latest の "suggestion"
[[nodiscard]] Html advice_panel(const portus::Json& suggestion, const GiftPlace& place);
//answer は GET /settings
[[nodiscard]] Html income_panel(const portus::Json& answer);

}
