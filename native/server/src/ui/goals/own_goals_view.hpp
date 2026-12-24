// Domain: web-frontend
#pragma once
//個別の目標 (Actio のタスクのうち kind = goal) と、毎朝の評価の並び
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::goal_screen {

inline constexpr const char* kOwnGoalsPath = "/ui/goals/own";

//Actio に聞くので時間が掛かることがある。1 つも無ければ、何も入っていない場所だけ
[[nodiscard]] Html own_goals_view(const Visit& visit, const std::string& month);

}
