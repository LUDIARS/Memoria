// Domain: web-frontend
#pragma once
//画面: ログ。支出は ui/spending、開発量は ui/dev_throughput、軌跡は ui/tracks
#include "ui/screens.hpp"

namespace memoria::server::ui {

void add_worklog_screens(Screens& screens);

}
