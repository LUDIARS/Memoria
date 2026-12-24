// Domain: plugin-framework
#pragma once
#include <vector>

#include <windows.h>

#include "window_placement.hpp"

namespace memoria::desktop {

//つながっている画面。先頭は主な画面
[[nodiscard]] std::vector<Screen> connected_screens();
//窓のいまの置き方 (最大化・最小化していても、元の大きさ)
[[nodiscard]] WindowPlacement placement_of(HWND window);

}
