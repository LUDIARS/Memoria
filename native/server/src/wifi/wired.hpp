// Domain: location-and-presence
#pragma once
//有線で繋がっているかを、差し込み口の名前から当てる (server/lib/wifi-info.ts の hasWiredConnection)
#include <string>
#include <string_view>
#include <vector>

#include "net/interfaces.hpp"

namespace memoria::server::wifi {

//WiFi・VPN・仮想の口ではない、有線らしい名前か
[[nodiscard]] bool is_wired_name(std::string_view name);
//有線らしい口に、リンクローカルでないアドレスが付いているか
[[nodiscard]] bool has_wired_connection(const std::vector<net::Interface>& interfaces);

}
