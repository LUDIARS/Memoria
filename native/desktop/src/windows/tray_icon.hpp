// Domain: plugin-framework
#pragma once
//タスクバーの隅の印と、そのメニュー
#include <functional>

#include <windows.h>

namespace memoria::desktop {

struct TrayActions {
	std::function<void()> open;
	std::function<bool()> starts_at_login;
	std::function<void(bool)> set_starts_at_login;
	std::function<void()> quit;
};

class TrayIcon {
public:
	//message は、印の操作を window へ知らせるのに使う番号
	TrayIcon(HWND window, UINT message, TrayActions actions);
	~TrayIcon();
	TrayIcon(const TrayIcon&) = delete;
	TrayIcon& operator=(const TrayIcon&) = delete;

	//エクスプローラーが起き直したときも、もう一度呼ぶ
	void show();
	void remove();
	[[nodiscard]] bool is_shown() const { return is_shown_; }
	//window に届いた message を渡す
	void handle(WPARAM where, LPARAM what);

private:
	void open_menu(POINT at);

	HWND window_;
	UINT message_;
	TrayActions actions_;
	HICON icon_ = nullptr;
	bool is_shown_ = false;
};

}
