// Domain: web-frontend
#pragma once
//画面: タスク。中身は Actio にあり、読むのも書くのも /api/tasks の取り次ぎを通す
#include "ui/screens.hpp"

namespace memoria::server::ui {

void add_task_screens(Screens& screens);

}
