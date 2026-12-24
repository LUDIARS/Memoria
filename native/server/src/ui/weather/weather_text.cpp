// Domain: web-frontend
#include "ui/weather/weather_text.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

namespace memoria::server::ui::weather_screen {

namespace {

struct CodeRange {
	double first = 0;
	double last = 0;
	std::string_view icon;
};

constexpr std::string_view kUnknown = "🌡";
constexpr std::array kIcons = std::to_array<CodeRange>({
	{ 0, 0, "☀️" }, { 1, 3, "⛅" }, { 45, 48, "🌫" }, { 51, 57, "🌦" }, { 61, 67, "🌧" }, { 71, 77, "🌨" }, { 80, 82, "🌧" }, { 85, 86, "🌨" }, { 95, 99, "⛈" },
});

}

std::string hour_text(std::string_view time) {
	constexpr std::size_t kFrom = 11;
	constexpr std::size_t kLength = 5;
	return time.size() < kFrom + kLength ? std::string(time) : std::string(time.substr(kFrom, kLength));
}

std::string_view icon_of(const portus::Json& weather_code) {
	if (!weather_code.is_number()) return kUnknown;
	const double code = weather_code.as_number();
	const auto found = std::ranges::find_if(kIcons, [code](const CodeRange& range) { return code >= range.first && code <= range.last; });
	return found == kIcons.end() ? kUnknown : found->icon;
}

}
