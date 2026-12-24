// Domain: web-frontend
#pragma once
//公開の目標と、事業ごとのロードマップの見た目
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::goal_screen {

inline constexpr const char* kPath = "/ui/goals";

//読めなければ、わけを中に出す (ロードマップのリポが無い PC でも、ほかの節は見られる)
[[nodiscard]] Html public_goals_view(const Visit& visit);
//month は "2026-03"
[[nodiscard]] Html roadmap_view(const Visit& visit, const std::string& month);

//"2026-03" → "2026年3月"
[[nodiscard]] std::string month_label(const std::string& month);

}
