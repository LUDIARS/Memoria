// Domain: web-frontend
#pragma once
//軌跡の画面のうち、1 日の分と、届いた点の記録
#include <string_view>

#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::track_screen {

inline constexpr const char* kPath = "/ui/worklog/tracks";

//日付の送りと、歩いた距離など。値は tracks.js が /api/locations から計算して入れる
[[nodiscard]] Html day_head(const Visit& visit, std::string_view date);
[[nodiscard]] Html map_part(const Visit& visit, bool has_map);
//作業場所にいた時間
[[nodiscard]] Html stays(const Visit& visit, std::string_view date);
[[nodiscard]] Html recent_fixes(const Visit& visit);
[[nodiscard]] Html recorded_days(const Visit& visit, std::string_view date);

}
