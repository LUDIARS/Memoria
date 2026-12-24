// Domain: plugin-framework
#include "tray_icon.hpp"

#include <string_view>
#include <utility>

#include <windows.h>
//windows.h の後に置く
#include <shellapi.h>
#include <windowsx.h>

#include "icon_resource.hpp"

namespace memoria::desktop {

namespace {

constexpr UINT kIconId = 1;
constexpr std::wstring_view kTip = L"Memoria — クリックで開く";

enum MenuItem : UINT { kOpen = 1, kAutoStart, kQuit };

NOTIFYICONDATAW icon_data(HWND window) {
	NOTIFYICONDATAW data{};
	data.cbSize = sizeof data;
	data.hWnd = window;
	data.uID = kIconId;
	return data;
}

}

TrayIcon::TrayIcon(HWND window, UINT message, TrayActions actions) : window_(window), message_(message), actions_(std::move(actions)) {
	icon_ = static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(kMemoriaIcon), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0));
}

TrayIcon::~TrayIcon() {
	remove();
	if (icon_ != nullptr) DestroyIcon(icon_);
}

void TrayIcon::show() {
	NOTIFYICONDATAW data = icon_data(window_);
	data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
	data.uCallbackMessage = message_;
	data.hIcon = icon_;
	kTip.copy(data.szTip, ARRAYSIZE(data.szTip) - 1);
	is_shown_ = true;		//エクスプローラーがまだ起きていなければ失敗するが、起きたときの知らせで、もう一度ここへ来る
	if (!Shell_NotifyIconW(NIM_ADD, &data)) return;
	data.uVersion = NOTIFYICON_VERSION_4;
	Shell_NotifyIconW(NIM_SETVERSION, &data);
}

void TrayIcon::remove() {
	if (!std::exchange(is_shown_, false)) return;
	NOTIFYICONDATAW data = icon_data(window_);
	Shell_NotifyIconW(NIM_DELETE, &data);
}

void TrayIcon::handle(WPARAM where, LPARAM what) {
	switch (LOWORD(what)) {
	case NIN_SELECT:
	case NIN_KEYSELECT:
	case WM_LBUTTONDBLCLK:
		actions_.open();
		break;
	case WM_CONTEXTMENU:
		open_menu({ GET_X_LPARAM(where), GET_Y_LPARAM(where) });
		break;
	default:
		break;
	}
}

void TrayIcon::open_menu(POINT at) {
	const bool is_auto = actions_.starts_at_login();
	const HMENU menu = CreatePopupMenu();
	if (menu == nullptr) return;
	AppendMenuW(menu, MF_STRING, kOpen, L"Memoria を開く");
	AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
	AppendMenuW(menu, MF_STRING | static_cast<UINT>(is_auto ? MF_CHECKED : MF_UNCHECKED), kAutoStart, L"ログイン時に自動起動");
	AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
	AppendMenuW(menu, MF_STRING, kQuit, L"Memoria を終了");
	SetMenuDefaultItem(menu, kOpen, FALSE);
	SetForegroundWindow(window_);		//これが無いと、ほかの所を押してもメニューが消えない
	const auto chosen = static_cast<UINT>(TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, at.x, at.y, window_, nullptr));
	PostMessageW(window_, WM_NULL, 0, 0);
	DestroyMenu(menu);
	if (chosen == kOpen) actions_.open();
	if (chosen == kAutoStart) actions_.set_starts_at_login(!is_auto);
	if (chosen == kQuit) actions_.quit();
}

}
