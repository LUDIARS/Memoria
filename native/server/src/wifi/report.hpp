// Domain: location-and-presence
#pragma once
//繋がっている WiFi を、OS のコマンドの出力から読む (server/lib/wifi-info.ts)
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace memoria::server::wifi {

struct Wifi {
	std::optional<std::string> ssid;
	std::optional<std::string> bssid;
};

//コマンドを 1 つ起こして、標準出力を返す。失敗したら nullopt
using RunCommand = std::function<std::optional<std::string>(const std::vector<std::string>& argv)>;

//netsh wlan show interfaces の出力。どちらも無ければ nullopt
[[nodiscard]] std::optional<Wifi> parse_netsh(std::string_view output);
//nmcli -t -f active,ssid,bssid dev wifi の出力。繋がっているものが無ければ、どちらも空
[[nodiscard]] Wifi parse_nmcli(std::string_view output);

[[nodiscard]] std::optional<Wifi> windows_wifi(const RunCommand& run);
[[nodiscard]] std::optional<Wifi> linux_wifi(const RunCommand& run);

}
