// Domain: location-and-presence
#include "wifi/report.hpp"

#include <cctype>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::wifi {

namespace {

std::vector<std::string> lines_of(std::string_view output) {
	std::vector<std::string> lines = portus::split(output, '\n');
	for (std::string& line : lines) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
	}
	return lines;
}

bool is_word(char c) {
	return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

//"    SSID                   : 名前" の名前。label で始まらない行・値の無い行は nullopt
std::optional<std::string> labelled_value(std::string_view line, std::string_view label) {
	line = portus::ecma_trim(line);
	if (!portus::starts_with(line, label) || (line.size() > label.size() && is_word(line[label.size()]))) return std::nullopt;
	const std::size_t colon = line.find(':');
	if (colon == std::string_view::npos) return std::nullopt;
	const std::string_view value = portus::ecma_trim(line.substr(colon + 1));
	if (value.empty()) return std::nullopt;
	return std::string(value);
}

//"\:" でない ":" で切り、"\:" は ":" に戻す
std::vector<std::string> split_escaped(std::string_view line) {
	std::vector<std::string> parts(1);
	for (std::size_t i = 0; i < line.size(); ++i) {
		if (line[i] == '\\' && i + 1 < line.size() && line[i + 1] == ':') {
			parts.back() += ':';
			++i;
		} else if (line[i] == ':') parts.emplace_back();
		else parts.back() += line[i];
	}
	return parts;
}

std::optional<std::string> non_empty(std::string_view text) {
	return text.empty() ? std::nullopt : std::optional(std::string(text));
}

std::optional<std::string> run_trimmed(const RunCommand& run, const std::vector<std::string>& argv) {
	return non_empty(portus::ecma_trim(run(argv).value_or("")));
}

}

std::optional<Wifi> parse_netsh(std::string_view output) {
	Wifi found;
	for (const std::string& line : lines_of(output)) {
		if (!found.bssid) found.bssid = labelled_value(line, "BSSID");
		if (!found.ssid) found.ssid = labelled_value(line, "SSID");
		if (found.ssid && found.bssid) break;
	}
	if (!found.ssid && !found.bssid) return std::nullopt;
	return found;
}

Wifi parse_nmcli(std::string_view output) {
	for (const std::string& line : lines_of(output)) {
		const std::vector<std::string> parts = split_escaped(line);
		if (parts[0] != "yes") continue;
		return { parts.size() > 1 ? non_empty(parts[1]) : std::nullopt, parts.size() > 2 ? non_empty(parts[2]) : std::nullopt };
	}
	return {};
}

std::optional<Wifi> windows_wifi(const RunCommand& run) {
	const std::optional<std::string> output = run({ "netsh", "wlan", "show", "interfaces" });
	return output ? parse_netsh(*output) : std::nullopt;
}

std::optional<Wifi> linux_wifi(const RunCommand& run) {
	Wifi found{ run_trimmed(run, { "iwgetid", "-r" }), run_trimmed(run, { "iwgetid", "-ar" }) };
	if (!found.ssid) {
		Wifi listed = parse_nmcli(run({ "nmcli", "-t", "-f", "active,ssid,bssid", "dev", "wifi" }).value_or(""));
		found.ssid = std::move(listed.ssid);
		if (listed.bssid) found.bssid = std::move(listed.bssid);
	}
	if (!found.ssid && !found.bssid) return std::nullopt;
	return found;
}

}
