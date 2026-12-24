// Domain: location-and-presence
#pragma once
//周りに見える WiFi の機器を、netsh の出力から読む (server/wifi-location.ts の parseNetshOutput)
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace memoria::server::wifi {

struct AccessPoint {
	std::string mac_address;				//小文字。"aa:bb:cc:dd:ee:ff"
	std::optional<double> signal_dbm;
};

//netsh wlan show networks mode=bssid の出力。項目の名前は Windows の言語で変わるので、値の形だけを見る
[[nodiscard]] std::vector<AccessPoint> parse_access_points(std::string_view output);

}
