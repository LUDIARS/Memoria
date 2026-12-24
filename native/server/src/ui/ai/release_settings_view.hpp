// Domain: web-frontend
#pragma once
//更新クローラーの設定: 毎日の巡回と、監視するサイト
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::ai_screen {

inline constexpr const char* kReleaseSettingsPath = "/ui/ai/releases/settings";

[[nodiscard]] Html release_settings(const portus::Json& config);

//id は開いているサイト。まだ無いものなら source_settings::kNewSource
[[nodiscard]] Html release_source_editor(const portus::Json& source, std::string_view id);

}
