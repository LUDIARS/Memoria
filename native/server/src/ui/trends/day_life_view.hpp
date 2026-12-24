// Domain: web-frontend
#pragma once
//傾向のうち、1 日の過ごし方: 作業時間・歩き・外にいた時間・コミット
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::trend_screen {

[[nodiscard]] Html work_hours_card(const Visit& visit, const std::string& days);
//歩いて使ったカロリーと、外にいた時間 (同じ GPS の集計を使う)
[[nodiscard]] Html walking_cards(const Visit& visit, const std::string& days);
//GitHub に聞くので時間が掛かる。設定していなければ、何も入っていない場所だけ
[[nodiscard]] Html commits_card(const Visit& visit, const std::string& days);

}
