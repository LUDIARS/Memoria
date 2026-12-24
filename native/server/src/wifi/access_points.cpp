// Domain: location-and-presence
#include "wifi/access_points.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include <portus/util.hpp>

#include "js/ascii_integer.hpp"

namespace memoria::server::wifi {

namespace {

constexpr std::size_t kMacAddressLength = 17;		//"aa:bb:cc:dd:ee:ff"
constexpr std::size_t kMaxPercentDigits = 3;

bool is_digit(char c) {
	return c >= '0' && c <= '9';
}

bool is_hex(char c) {
	return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool is_mac_address(std::string_view text) {
	for (std::size_t i = 0; i < text.size(); ++i) {
		if (i % 3 == 2 ? text[i] != ':' : !is_hex(text[i])) return false;
	}
	return text.size() == kMacAddressLength;
}

std::optional<std::string> find_mac_address(std::string_view line) {
	for (std::size_t i = 0; i + kMacAddressLength <= line.size(); ++i) {
		const std::string_view part = line.substr(i, kMacAddressLength);
		if (is_mac_address(part)) return portus::to_lower(part);
	}
	return std::nullopt;
}

//初めの「% の付いた数」。4 桁以上なら終わりの 3 桁 (正規表現 \d{1,3}\s*% と同じ)
std::optional<double> find_percent(std::string_view line) {
	for (std::size_t sign = line.find('%'); sign != std::string_view::npos; sign = line.find('%', sign + 1)) {
		const std::string_view before = line.substr(0, sign);
		const std::string_view number = before.substr(0, before.find_last_not_of(" \t") + 1);
		std::size_t digits = 0;
		while (digits < kMaxPercentDigits && digits < number.size() && is_digit(number[number.size() - digits - 1])) ++digits;
		if (digits > 0) return js::parse_ascii_integer<int>(number.substr(number.size() - digits));
	}
	return std::nullopt;
}

//Windows は 0〜100% で出すので、100% を -50 dBm、0% を -100 dBm とみなす
double to_dbm(double percent) {
	return std::floor(-100 + percent * 0.5 + 0.5);
}

}

std::vector<AccessPoint> parse_access_points(std::string_view output) {
	std::vector<AccessPoint> found;
	while (!output.empty()) {
		const std::size_t end = output.find('\n');
		const std::string_view line = output.substr(0, end);
		output.remove_prefix(end == std::string_view::npos ? output.size() : end + 1);
		if (std::optional<std::string> address = find_mac_address(line)) {
			found.push_back({ std::move(*address), std::nullopt });
		} else if (!found.empty()) {
			if (const std::optional<double> percent = find_percent(line); percent && *percent <= 100) found.back().signal_dbm = to_dbm(*percent);
		}
	}
	//同じ機器が、チャネルごとに何度も出ることがある。初めのものを残す
	std::vector<AccessPoint> unique;
	for (AccessPoint& point : found) {
		if (std::ranges::find(unique, point.mac_address, &AccessPoint::mac_address) == unique.end()) unique.push_back(std::move(point));
	}
	return unique;
}

}
