// Domain: web-frontend
#pragma once
//見に行く店の設定
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::shopping_screen {

inline constexpr const char* kPath = "/ui/shopping";
inline constexpr const char* kSettingsPath = "/ui/shopping/settings";

[[nodiscard]] Html shop_settings(const portus::Json& config);

//id は開いている店。まだ無いものなら source_settings::kNewSource
[[nodiscard]] Html shop_editor(const portus::Json& shop, std::string_view id);

}
