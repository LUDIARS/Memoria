// Domain: location-and-presence
#include "wifi/wired.hpp"

#include <algorithm>
#include <iterator>

#include <portus/util.hpp>

namespace memoria::server::wifi {

namespace {

constexpr std::string_view kOtherPrefixes[] = {
	"wlan", "wlp", "wlx", "wifi", "wi-fi", "wi fi", "wireless", "airport",
	"utun", "tap", "tun", "vethernet", "veth", "vmnet", "virtualbox", "hyper-v", "wsl", "tailscale", "zerotier", "wireguard", "cloudflare",
};
constexpr std::string_view kWiredParts[] = { "ethernet", "enp", "ens", "eno", "enx", "イーサネット" };

bool has_eth_number(std::string_view name) {
	for (std::size_t at = name.find("eth"); at != std::string_view::npos; at = name.find("eth", at + 1)) {
		if (at + 3 < name.size() && name[at + 3] >= '0' && name[at + 3] <= '9') return true;
	}
	return false;
}

//「ローカル エリア接続」の英語名 (Local Area Connection)
bool is_local_area(std::string_view name) {
	const std::size_t local = name.find("local");
	return local != std::string_view::npos && name.find("area", local) != std::string_view::npos;
}

}

bool is_wired_name(std::string_view name) {
	const std::string lower = portus::to_lower(name);
	if (lower == "en0" || lower == "en1") return false;		//Mac の WiFi
	if (std::ranges::any_of(kOtherPrefixes, [&](std::string_view prefix) { return portus::starts_with(lower, prefix); })) return false;
	return std::ranges::any_of(kWiredParts, [&](std::string_view part) { return lower.find(part) != std::string::npos; }) || has_eth_number(lower) || is_local_area(lower);
}

bool has_wired_connection(const std::vector<net::Interface>& interfaces) {
	const auto is_link_local = [](const std::string& address) { return portus::starts_with(address, "fe80") || portus::starts_with(address, "169.254."); };
	return std::ranges::any_of(interfaces, [&](const net::Interface& found) {
		return !found.is_loopback && is_wired_name(found.name) && !std::ranges::all_of(found.addresses, is_link_local);
	});
}

}
