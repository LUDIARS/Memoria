// Domain: plugin-framework
#include "main_window.hpp"

#include <exception>
#include <utility>

#include "icon_resource.hpp"
#include "screens.hpp"
#include "wide_text.hpp"
#include "windows_error.hpp"

namespace memoria::desktop {

namespace {

constexpr UINT kRunPosted = WM_APP + 3;
//画面の下地と同じ色 (#fafbfd)。読み込む間に、白く光らない
constexpr COLORREF kBackground = RGB(0xfa, 0xfb, 0xfd);
constexpr COLORREF kInk = RGB(0x33, 0x3a, 0x45);
constexpr int kFontPoints = 11;
constexpr int kPointsPerInch = 72;
constexpr int kMargin = 32;

void register_class(WNDPROC procedure, HBRUSH background) {
	WNDCLASSEXW description{};
	description.cbSize = sizeof description;
	description.style = CS_HREDRAW | CS_VREDRAW;
	description.lpfnWndProc = procedure;
	description.hInstance = GetModuleHandleW(nullptr);
	description.hIcon = LoadIconW(description.hInstance, MAKEINTRESOURCEW(kMemoriaIcon));
	description.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	description.hbrBackground = background;
	description.lpszClassName = kMainWindowClass;
	if (RegisterClassExW(&description) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) throw WindowsError("窓を用意できません", GetLastError());
}

}

MainWindow::MainWindow(const WindowPlacement& first, MainWindowEvents events)
	: events_(std::move(events)), background_(CreateSolidBrush(kBackground)), taskbar_created_(RegisterWindowMessageW(L"TaskbarCreated")), opens_maximized_(first.is_maximized) {
	register_class(&MainWindow::procedure, background_);
	const WindowRect& rect = first.rect;
	window_ = CreateWindowExW(0, kMainWindowClass, L"Memoria", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, rect.left, rect.top, rect.width, rect.height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	if (window_ == nullptr) throw WindowsError("窓を作れません", GetLastError());
	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): 窓に持たせる値は LONG_PTR で渡す Win32 の決まり (§C2.5)
	SetWindowLongPtrW(window_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));		//作っている途中の知らせは受けない
	//管理者として動いていても、エクスプローラーが起き直した知らせを受け取る
	ChangeWindowMessageFilterEx(window_, taskbar_created_, MSGFLT_ALLOW, nullptr);
	change_font();
}

MainWindow::~MainWindow() {
	if (window_ != nullptr) {
		SetWindowLongPtrW(window_, GWLP_USERDATA, 0);
		DestroyWindow(window_);
	}
	UnregisterClassW(kMainWindowClass, GetModuleHandleW(nullptr));
	if (font_ != nullptr) DeleteObject(font_);
	DeleteObject(background_);
}

RECT MainWindow::inside() const {
	RECT rect{};
	GetClientRect(window_, &rect);
	return rect;
}

WindowPlacement MainWindow::placement() const {
	WindowPlacement now = placement_of(window_);
	if (opens_maximized_) now.is_maximized = true;		//最大化で覚えていて、まだ 1 度も出していない
	return now;
}

void MainWindow::show() {
	if (IsIconic(window_)) ShowWindow(window_, SW_RESTORE);
	else if (!is_visible()) ShowWindow(window_, std::exchange(opens_maximized_, false) ? SW_SHOWMAXIMIZED : SW_SHOW);
	SetForegroundWindow(window_);
}

void MainWindow::hide() {
	ShowWindow(window_, SW_HIDE);
}

void MainWindow::set_title(const std::wstring& title) {
	SetWindowTextW(window_, title.empty() ? L"Memoria" : title.c_str());
}

void MainWindow::set_notice(const std::string& text) {
	notice_ = wide(text);
	InvalidateRect(window_, nullptr, TRUE);
}

void MainWindow::post(std::function<void()> task) {
	{
		const std::lock_guard lock(mutex_);
		posted_.push_back(std::move(task));
	}
	PostMessageW(window_, kRunPosted, 0, 0);
}

void MainWindow::run_messages() {
	MSG message{};
	while (GetMessageW(&message, nullptr, 0, 0) > 0) {
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}
}

void MainWindow::run_posted() {
	std::vector<std::function<void()>> tasks;
	{
		const std::lock_guard lock(mutex_);
		tasks.swap(posted_);
	}
	for (const std::function<void()>& task : tasks) {
		try {
			task();
		} catch (const std::exception& error) {
			report_failure("a posted task failed", error.what());		//1 つの失敗で、残りを止めない
		}
	}
}

void MainWindow::change_font() {
	const int dpi = static_cast<int>(GetDpiForWindow(window_));
	const HFONT font = CreateFontW(-MulDiv(kFontPoints, dpi, kPointsPerInch), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE, L"Yu Gothic UI");
	if (font == nullptr) return;
	if (font_ != nullptr) DeleteObject(font_);
	font_ = font;
}

void MainWindow::fit_to_dpi(const RECT& suggested) {
	change_font();
	SetWindowPos(window_, nullptr, suggested.left, suggested.top, suggested.right - suggested.left, suggested.bottom - suggested.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

void MainWindow::paint() {
	PAINTSTRUCT area{};
	const HDC canvas = BeginPaint(window_, &area);
	if (!notice_.empty()) {
		const RECT all = inside();
		const int margin = MulDiv(kMargin, static_cast<int>(GetDpiForWindow(window_)), kPlainDpi);
		RECT text{ all.left + margin, all.top + margin, all.right - margin, all.bottom - margin };
		const HGDIOBJ previous = font_ != nullptr ? SelectObject(canvas, font_) : nullptr;
		SetBkMode(canvas, TRANSPARENT);
		SetTextColor(canvas, kInk);
		constexpr UINT kStyle = DT_CENTER | DT_WORDBREAK | DT_NOPREFIX;
		RECT needed = text;
		const int height = DrawTextW(canvas, notice_.c_str(), -1, &needed, kStyle | DT_CALCRECT);
		if (height < text.bottom - text.top) text.top += (text.bottom - text.top - height) / 2;
		DrawTextW(canvas, notice_.c_str(), -1, &text, kStyle);
		if (previous != nullptr) SelectObject(canvas, previous);
	}
	EndPaint(window_, &area);
}

LRESULT CALLBACK MainWindow::procedure(HWND window, UINT message, WPARAM wide_value, LPARAM long_value) {
	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): 上で持たせた this をそのまま受け取る (§C2.5)
	auto* const self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
	if (self == nullptr) return DefWindowProcW(window, message, wide_value, long_value);
	try {
		return self->handle_message(message, wide_value, long_value);
	} catch (const std::exception& error) {
		report_failure("a window message failed", error.what());		//例外は、Windows の中を越えて投げられない
		return 0;
	}
}

LRESULT MainWindow::handle_message(UINT message, WPARAM wide_value, LPARAM long_value) {
	if (message == taskbar_created_ && taskbar_created_ != 0) {
		events_.on_taskbar_created();
		return 0;
	}
	switch (message) {
	case kRunPosted:
		run_posted();
		return 0;
	case kShowWindowMessage:
		events_.on_show_request();
		return 0;
	case kTrayMessage:
		events_.on_tray(wide_value, long_value);
		return 0;
	case WM_CLOSE:
		events_.on_close();
		return 0;
	case WM_SHOWWINDOW:
		events_.on_visibility(wide_value != FALSE);
		break;
	case WM_SIZE:
		if (is_visible()) events_.on_visibility(wide_value != SIZE_MINIMIZED);
		if (wide_value != SIZE_MINIMIZED) events_.on_layout();
		return 0;
	case WM_MOVE:
		events_.on_layout();
		return 0;
	case WM_SETFOCUS:
		events_.on_focus();
		return 0;
	case WM_GETMINMAXINFO: {
		const WindowSize smallest = smallest_window(static_cast<int>(GetDpiForWindow(window_)));
		// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): WM_GETMINMAXINFO の lParam は MINMAXINFO を指す (§C2.5)
		reinterpret_cast<MINMAXINFO*>(long_value)->ptMinTrackSize = { smallest.width, smallest.height };
		return 0;
	}
	case WM_DPICHANGED:
		// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): WM_DPICHANGED の lParam は RECT を指す (§C2.5)
		fit_to_dpi(*reinterpret_cast<const RECT*>(long_value));
		return 0;
	case WM_PAINT:
		paint();
		return 0;
	case WM_ENDSESSION:
		if (wide_value != FALSE) events_.on_session_end();
		return 0;
	default:
		break;
	}
	return DefWindowProcW(window_, message, wide_value, long_value);
}

}
