// Domain: web-frontend
#pragma once
//作業場所の一覧と、いまいる場所の確かめ
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::workplace_screen {

inline constexpr const char* kPath = "/ui/database/workplace";
inline constexpr const char* kNewPlace = "new";
//現在地を入れた状態で始める、新しい場所
inline constexpr const char* kPlaceHere = "here";

//番地の ?open=
[[nodiscard]] std::string opened_address(const std::string& id);

[[nodiscard]] Html list_view(const portus::Json& places, bool can_check_in);

}
