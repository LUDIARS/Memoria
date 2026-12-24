// Domain: plugin-framework
#include "window_placement.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include <portus/json.hpp>

namespace memoria::desktop {

using portus::Json;

namespace {

//Electron 版と同じ大きさ (96 dpi での値)
constexpr WindowSize kFirstSize{ 1440, 900 };
constexpr WindowSize kSmallestSize{ 980, 600 };

constexpr std::size_t kMaxFileBytes = 4096;
constexpr double kFarthest = 100'000;		//画面の座標としてあり得る範囲。足し算であふれない
constexpr int kLowestDpi = 48;
constexpr int kHighestDpi = 960;
constexpr int kGrabbable = 100;				//題名の所がこれだけ画面に掛かっていれば、つかんで動かせる

int scaled(int length, int from_dpi, int to_dpi) {
	return static_cast<int>(static_cast<long long>(length) * to_dpi / from_dpi);
}

std::optional<int> whole(const Json& value, double lowest, double highest) {
	if (!value.is_number()) return std::nullopt;
	const double number = value.as_number();
	if (std::floor(number) != number || number < lowest || number > highest) return std::nullopt;
	return static_cast<int>(number);
}

//2 つの区間の重なりの長さ
int overlap(int start_a, int length_a, int start_b, int length_b) {
	return std::max(0, std::min(start_a + length_a, start_b + length_b) - std::max(start_a, start_b));
}

bool is_reachable(const WindowRect& window, const WindowRect& area) {
	const bool has_title_bar = window.top >= area.top && window.top < area.top + area.height;
	return has_title_bar && overlap(window.left, window.width, area.left, area.width) >= std::min(kGrabbable, window.width);
}

WindowRect centered(const Screen& screen) {
	const int width = std::min(scaled(kFirstSize.width, kPlainDpi, screen.dpi), screen.area.width);
	const int height = std::min(scaled(kFirstSize.height, kPlainDpi, screen.dpi), screen.area.height);
	return { screen.area.left + (screen.area.width - width) / 2, screen.area.top + (screen.area.height - height) / 2, width, height };
}

}

std::optional<WindowPlacement> read_placement(std::string_view json) {
	if (json.size() > kMaxFileBytes) return std::nullopt;
	Json saved;
	try {
		saved = Json::parse(json, std::size_t{ 4 });
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
	const std::optional<int> left = whole(saved.at("left"), -kFarthest, kFarthest);
	const std::optional<int> top = whole(saved.at("top"), -kFarthest, kFarthest);
	const std::optional<int> width = whole(saved.at("width"), 1, kFarthest);
	const std::optional<int> height = whole(saved.at("height"), 1, kFarthest);
	const std::optional<int> dpi = whole(saved.at("dpi"), kLowestDpi, kHighestDpi);
	if (!left || !top || !width || !height || !dpi) return std::nullopt;
	return WindowPlacement{ { *left, *top, *width, *height }, *dpi, saved.at("maximized").as_bool() };
}

std::string write_placement(const WindowPlacement& placement) {
	return Json::object({
		{ "left", placement.rect.left }, { "top", placement.rect.top }, { "width", placement.rect.width }, { "height", placement.rect.height },
		{ "dpi", placement.dpi }, { "maximized", placement.is_maximized },
	}).dump();
}

WindowPlacement placement_on(const std::vector<Screen>& screens, const std::optional<WindowPlacement>& saved) {
	const Screen& main_screen = screens.front();
	if (!saved) return { centered(main_screen), main_screen.dpi, false };
	const auto home = std::ranges::find_if(screens, [&](const Screen& screen) { return is_reachable(saved->rect, screen.area); });
	if (home == screens.end()) return { centered(main_screen), main_screen.dpi, saved->is_maximized };
	const WindowSize smallest = smallest_window(home->dpi);
	WindowPlacement placement{ saved->rect, home->dpi, saved->is_maximized };
	placement.rect.width = std::clamp(scaled(saved->rect.width, saved->dpi, home->dpi), smallest.width, std::max(smallest.width, home->area.width));
	placement.rect.height = std::clamp(scaled(saved->rect.height, saved->dpi, home->dpi), smallest.height, std::max(smallest.height, home->area.height));
	return placement;
}

WindowSize smallest_window(int dpi) {
	return { scaled(kSmallestSize.width, kPlainDpi, dpi), scaled(kSmallestSize.height, kPlainDpi, dpi) };
}

}
