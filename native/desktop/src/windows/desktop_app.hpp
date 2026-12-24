// Domain: plugin-framework
#pragma once
//デスクトップ版の組み立て。窓・印・本体・画面をつなぐ
#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <string>

#include <portus/log.hpp>
#include <portus/thread_pool.hpp>

#include "launch_options.hpp"
#include "main_window.hpp"
#include "page_address.hpp"
#include "page_bridge.hpp"
#include "server_supervisor.hpp"
#include "tray_icon.hpp"
#include "web_page.hpp"

namespace memoria::desktop {

//Thread-safety: main-thread-only (窓のスレッド)。ほかのスレッドの結果は MainWindow::post で窓のスレッドへ渡す
class DesktopApp {
public:
	DesktopApp(LaunchOptions options, OwnAddress own, portus::Logger log);
	~DesktopApp();
	DesktopApp(const DesktopApp&) = delete;
	DesktopApp& operator=(const DesktopApp&) = delete;

	//「Memoria を終了」まで戻らない
	void run();

private:
	[[nodiscard]] MainWindowEvents window_events();
	[[nodiscard]] TrayActions tray_actions();
	[[nodiscard]] WebPageEvents page_events();
	[[nodiscard]] BridgeActions bridge_actions();

	//本体の様子 (窓のスレッドで)
	void server_is_ready();
	void server_is_silent(NoticeKind kind, const std::string& detail);

	void open_window();
	void hide_window();
	void ensure_page();
	void show_page();
	void show_notice(NoticeKind kind, const std::string& detail);
	void drop_page(NoticeKind kind, const std::string& detail);
	void check_in_once();
	void open_outside(const std::string& url);
	void set_auto_launch(bool enabled);

	void remember_placement();
	void finish(std::chrono::milliseconds patience);
	void quit();

	LaunchOptions options_;
	OwnAddress own_;
	portus::Logger log_;
	std::filesystem::path program_;
	std::filesystem::path folder_;
	std::shared_ptr<std::atomic<bool>> is_ending_ = std::make_shared<std::atomic<bool>>(false);
	bool is_ready_ = false;
	bool wants_window_;				//本体が起きたら窓を出す
	bool has_checked_in_ = false;
	std::unique_ptr<WebPage> page_;
	MainWindow window_;
	TrayIcon tray_;
	ServerSupervisor supervisor_;
	portus::ThreadPool workers_;	//数秒かかる調べもの (WiFi)
};

}
