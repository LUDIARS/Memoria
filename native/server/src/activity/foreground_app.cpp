// Domain: activity-tracking
#include "activity/foreground_app.hpp"

#include <cmath>
#include <string_view>
#include <utility>

#include <portus/text.hpp>

#include "js/coerce.hpp"

namespace memoria::server::activity {

namespace {

constexpr const char* kFrontAppScript = R"(
tell application "System Events"
  set frontApp to first process whose frontmost is true
  set procName to name of frontApp
  set winTitle to ""
  try
    set winTitle to name of front window of frontApp
  end try
  return procName & "|" & winTitle
end tell)";

std::optional<std::string> trimmed_output(const RunCommand& run, const std::vector<std::string>& argv) {
	const std::optional<std::string> out = run(argv);
	return out ? std::optional(std::string(portus::ecma_trim(*out))) : std::nullopt;
}

std::optional<std::string> non_empty(std::string text) {
	return text.empty() ? std::nullopt : std::optional(std::move(text));
}

std::string process_of_window(const RunCommand& run, const std::string& window) {
	const std::optional<std::string> pid = trimmed_output(run, { "xdotool", "getwindowpid", window });
	const std::optional<double> number = pid ? portus::js_number(*pid) : std::nullopt;
	if (!number || !std::isfinite(*number)) return "unknown";
	const std::string name = trimmed_output(run, { "ps", "-p", js::to_string(*number), "-o", "comm=" }).value_or("");
	return name.empty() ? "unknown" : name;
}

}

std::optional<ForegroundApp> foreground_from_xdotool(const RunCommand& run) {
	const std::string window = trimmed_output(run, { "xdotool", "getactivewindow" }).value_or("");
	if (window.empty()) return std::nullopt;
	std::optional<std::string> title = trimmed_output(run, { "xdotool", "getwindowname", window });
	if (!title) return std::nullopt;
	return ForegroundApp{ process_of_window(run, window), non_empty(*std::move(title)) };
}

std::optional<ForegroundApp> foreground_from_osascript(const RunCommand& run) {
	const std::string out = trimmed_output(run, { "osascript", "-e", kFrontAppScript }).value_or("");
	const std::size_t bar = out.find('|');
	const std::string name = out.substr(0, bar);
	if (name.empty()) return std::nullopt;
	const std::string rest = bar == std::string::npos ? "" : out.substr(bar + 1);
	return ForegroundApp{ name, non_empty(rest.substr(0, rest.find('|'))) };
}

}
