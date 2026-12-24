// Domain: web-frontend
#pragma once
//軌跡の画面のヘルプと、OwnTracks の設定のしかた
#include "ui/markup.hpp"

namespace memoria::server::ui::track_screen {

[[nodiscard]] Html help();
[[nodiscard]] Html owntracks_guide();

}
