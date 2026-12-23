#pragma once
//この本体が動いている PC の、いまの WiFi と有線
#include <atomic>

#include "wifi/report.hpp"

namespace memoria::server::wifi {

//OS のコマンドを起こすので、数秒かかることがある。調べられない・繋がっていないなら nullopt
[[nodiscard]] std::optional<Wifi> current_wifi(const std::atomic<bool>& stop);
[[nodiscard]] bool is_wired_now();
//Node の process.platform
[[nodiscard]] const char* platform_name();

}
