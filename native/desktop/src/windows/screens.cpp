// Domain: plugin-framework
#include "screens.hpp"

#include <windows.h>
//windows.h の後に置く
#include <shellscalingapi.h>

namespace memoria::desktop {

namespace {

WindowRect rect_of(const RECT& rect) {
	return { rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top };
}

BOOL CALLBACK collect(HMONITOR monitor, HDC, LPRECT, LPARAM target) {
	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): 下で渡した screens をそのまま受け取る (§C2.5)
	auto& screens = *reinterpret_cast<std::vector<Screen>*>(target);
	MONITORINFO info{};
	info.cbSize = sizeof info;
	if (!GetMonitorInfoW(monitor, &info)) return TRUE;
	UINT dpi_x = USER_DEFAULT_SCREEN_DPI;
	UINT dpi_y = USER_DEFAULT_SCREEN_DPI;
	GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpi_x, &dpi_y);
	const Screen screen{ rect_of(info.rcWork), static_cast<int>(dpi_x) };
	const bool is_main = (info.dwFlags & MONITORINFOF_PRIMARY) != 0;
	screens.insert(is_main ? screens.begin() : screens.end(), screen);
	return TRUE;
}

}

std::vector<Screen> connected_screens() {
	std::vector<Screen> screens;
	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): EnumDisplayMonitors は渡す値を LPARAM で受け取る (§C2.5)
	EnumDisplayMonitors(nullptr, nullptr, collect, reinterpret_cast<LPARAM>(&screens));
	if (screens.empty()) screens.push_back({ { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) }, kPlainDpi });
	return screens;
}

WindowPlacement placement_of(HWND window) {
	WINDOWPLACEMENT placement{};
	placement.length = sizeof placement;
	GetWindowPlacement(window, &placement);
	WindowRect rect = rect_of(placement.rcNormalPosition);
	//rcNormalPosition は、タスクバーを除いた所の左上から数えた値
	MONITORINFO info{};
	info.cbSize = sizeof info;
	if (GetMonitorInfoW(MonitorFromRect(&placement.rcNormalPosition, MONITOR_DEFAULTTONEAREST), &info)) {
		rect.left += info.rcWork.left - info.rcMonitor.left;
		rect.top += info.rcWork.top - info.rcMonitor.top;
	}
	const bool is_maximized = placement.showCmd == SW_SHOWMAXIMIZED || (placement.showCmd == SW_SHOWMINIMIZED && (placement.flags & WPF_RESTORETOMAXIMIZED) != 0);
	return { rect, static_cast<int>(GetDpiForWindow(window)), is_maximized };
}

}
