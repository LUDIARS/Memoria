// Domain: plugin-framework
#pragma once
//デスクトップ版のただ 1 つの窓。画面 (WebView2) を出せない間は、代わりの文を出す
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <windows.h>

#include "window_placement.hpp"

namespace memoria::desktop {

inline constexpr const wchar_t* kMainWindowClass = L"MemoriaDesktopWindow";
inline constexpr UINT kShowWindowMessage = WM_APP + 1;		//2 つ目に起こしたものから
inline constexpr UINT kTrayMessage = WM_APP + 2;

//どれも、窓のスレッドで呼ぶ
struct MainWindowEvents {
	std::function<void()> on_show_request;
	std::function<void()> on_close;								//× を押した。窓は消していない
	std::function<void()> on_layout;							//大きさ・場所が変わった
	std::function<void(bool)> on_visibility;					//最小化した・隠した・出した
	std::function<void()> on_focus;
	std::function<void(WPARAM, LPARAM)> on_tray;
	std::function<void()> on_taskbar_created;
	std::function<void()> on_session_end;						//ログオフ・電源を切る。戻ったら、すぐに終わらされる
};

//Thread-safety: main-thread-only (窓を作ったスレッド)。post だけは、どのスレッドから呼んでもよい
class MainWindow {
public:
	//作るだけで、出さない。失敗は WindowsError
	MainWindow(const WindowPlacement& first, MainWindowEvents events);
	~MainWindow();
	MainWindow(const MainWindow&) = delete;
	MainWindow& operator=(const MainWindow&) = delete;

	[[nodiscard]] HWND handle() const { return window_; }
	[[nodiscard]] bool is_visible() const { return IsWindowVisible(window_) != 0; }
	[[nodiscard]] bool is_minimized() const { return IsIconic(window_) != 0; }
	[[nodiscard]] bool shows_page() const { return notice_.empty(); }
	[[nodiscard]] RECT inside() const;
	[[nodiscard]] WindowPlacement placement() const;

	void show();		//最小化していれば戻し、前へ出す
	void hide();
	void set_title(const std::wstring& title);
	//画面の代わりに出す文。空なら何も出さない
	void set_notice(const std::string& text);

	//窓のスレッドで、後から実行する。どのスレッドから呼んでもよい。窓を閉じた後は捨てる
	void post(std::function<void()> task);
	//quit が呼ばれるまで回す
	static void run_messages();
	static void quit() { PostQuitMessage(0); }

private:
	static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wide_value, LPARAM long_value);
	LRESULT handle_message(UINT message, WPARAM wide_value, LPARAM long_value);
	void run_posted();
	void paint();
	void fit_to_dpi(const RECT& suggested);
	void change_font();

	MainWindowEvents events_;
	HWND window_ = nullptr;
	HFONT font_ = nullptr;
	HBRUSH background_ = nullptr;
	UINT taskbar_created_ = 0;
	bool opens_maximized_;
	std::wstring notice_;
	std::mutex mutex_;
	std::vector<std::function<void()>> posted_;
};

}
