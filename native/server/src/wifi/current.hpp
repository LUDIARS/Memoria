// Domain: location-and-presence
#pragma once
//この本体が動いている PC の、いまの WiFi と有線
#include <atomic>

#include "wifi/report.hpp"

namespace memoria::server::wifi {

//OS のコマンドを起こす口。10 秒で諦める。stop は、戻り値を使い終わるまで生かしておく
[[nodiscard]] RunCommand os_commands(const std::atomic<bool>& stop);

//OS のコマンドを起こすので、数秒かかることがある。調べられない・繋がっていないなら nullopt
[[nodiscard]] std::optional<Wifi> current_wifi(const std::atomic<bool>& stop);
[[nodiscard]] bool is_wired_now();
//Node の process.platform
[[nodiscard]] const char* platform_name();

}
