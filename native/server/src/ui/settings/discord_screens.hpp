// Domain: web-frontend
#pragma once
//設定 > Discord。タスクの通知のきっかけ (時刻と乱数) は、C++ 版に無いので作らない (計画書の 7 章)
#include "ui/screens.hpp"

namespace memoria::server::ui {

void add_discord_settings_screens(Screens& screens);

}
