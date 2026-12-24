// Domain: plugin-framework
#pragma once
//WebPage の中身。web_page*.cpp だけが読む
#include <memory>
#include <string>

#include <windows.h>
//WebView2.h は interface を使う。WIN32_LEAN_AND_MEAN の windows.h は連れて来ない
#include <objbase.h>
//windows.h の後に置く
#include <WebView2.h>

#include "com_callback.hpp"
#include "web_page.hpp"

namespace memoria::desktop {

//WebView2 の呼び戻しは weak_ptr で持つ。WebPage を消した後に届いたものは、何もしない
struct WebPage::State : std::enable_shared_from_this<State> {
	State(HWND parent_window, OwnAddress own_address, WebPageOptions page_options, WebPageEvents page_events);

	void start();
	void close();
	void navigate(const std::string& url);
	[[nodiscard]] bool shows_own_page() const;

	HWND parent;
	OwnAddress own;
	WebPageOptions options;
	WebPageEvents events;
	std::string wanted_url;
	bool is_visible = false;
	bool is_closed = false;
	ComPtr<ICoreWebView2Environment> environment;
	ComPtr<ICoreWebView2Controller> controller;
	ComPtr<ICoreWebView2> view;

private:
	void fail(NoticeKind kind, HRESULT reason);
	void make_controller();
	void adopt(ICoreWebView2Controller* made);
	void apply_settings();
	void watch_navigation();
	void watch_page();
	void add_script();

	void on_navigation_starting(ICoreWebView2NavigationStartingEventArgs* arguments);
	void on_navigation_completed(ICoreWebView2NavigationCompletedEventArgs* arguments);
	void on_new_window(ICoreWebView2NewWindowRequestedEventArgs* arguments);
	void on_message(ICoreWebView2WebMessageReceivedEventArgs* arguments);
	void on_permission(ICoreWebView2PermissionRequestedEventArgs* arguments);
	void on_process_failed(ICoreWebView2ProcessFailedEventArgs* arguments);
};

}
