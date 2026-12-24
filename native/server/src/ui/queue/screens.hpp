// Domain: web-frontend
#pragma once
//画面: キュー (/ui/queue)。裏の仕事の、動いているもの・待っているもの・済んだもの
#include "ui/screens.hpp"

namespace memoria::server::ui {

void add_queue_screens(Screens& screens);

}
