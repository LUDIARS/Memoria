// Domain: plugin-framework
#include "desktop_app.hpp"

#include <cstddef>
#include <exception>
#include <fstream>
#include <optional>
#include <utility>

#include <memoria/shared/env.hpp>
#include <memoria/shared/file_text.hpp>
#include <memoria/shared/program_path.hpp>

#include "login_item.hpp"
#include "own_server.hpp"
#include "screens.hpp"
#include "system_browser.hpp"
#include "user_folder.hpp"
#include "wide_text.hpp"
#include "wifi/current.hpp"

namespace memoria::desktop {

namespace {

using namespace std::chrono_literals;

constexpr std::size_t kWorkers = 1;
constexpr std::size_t kMaxPlacementBytes = 4096;
constexpr const char* kPlacementFile = "window.json";
//本体は、答えかけの要求を 5 秒まで待ってから止まる
constexpr std::chrono::milliseconds kServerPatience = 8s;
constexpr std::chrono::milliseconds kServerPatienceAtLogoff = 3s;		//Windows が待ってくれるのは 5 秒ほど

WindowPlacement first_placement(const std::filesystem::path& folder) {
	const std::optional<std::string> saved = shared::read_file(folder / kPlacementFile, kMaxPlacementBytes);
	return placement_on(connected_screens(), saved ? read_placement(*saved) : std::nullopt);
}

}

DesktopApp::DesktopApp(LaunchOptions options, OwnAddress own, portus::Logger log)
	: options_(options), own_(std::move(own)), log_(std::move(log)), program_(shared::program_path()), folder_(user_folder()), wants_window_(!options.is_hidden),
	  window_(first_placement(folder_), window_events()), tray_(window_.handle(), kTrayMessage, tray_actions()),
	  supervisor_(own_.port(), find_server(shared::read_env, program_), log_,
		  { .on_ready = [this] { window_.post([this] { server_is_ready(); }); },
			  .on_silent = [this](NoticeKind kind, const std::string& detail) { window_.post([this, kind, detail] { server_is_silent(kind, detail); }); } }),
	  workers_(kWorkers) {
	show_notice(NoticeKind::connecting, {});
}

DesktopApp::~DesktopApp() {
	*is_ending_ = true;
	page_.reset();		//窓より先に閉じる
}

void DesktopApp::run() {
	supervisor_.start();
	MainWindow::run_messages();
}

MainWindowEvents DesktopApp::window_events() {
	return {
		.on_show_request = [this] { open_window(); },
		.on_close = [this] { hide_window(); },
		.on_layout = [this] {
			if (page_) page_->fill(window_.inside());
		},
		.on_visibility = [this](bool visible) {
			if (page_) page_->set_visible(visible && window_.shows_page());
		},
		.on_focus = [this] {
			if (page_) page_->focus();
		},
		.on_tray = [this](WPARAM where, LPARAM what) { tray_.handle(where, what); },
		.on_taskbar_created = [this] {
			if (tray_.is_shown()) tray_.show();
		},
		.on_session_end = [this] {
			remember_placement();
			finish(kServerPatienceAtLogoff);
		},
	};
}

TrayActions DesktopApp::tray_actions() {
	return {
		.open = [this] { open_window(); },
		.starts_at_login = [this] { return starts_at_login(program_); },
		.set_starts_at_login = [this](bool enabled) {
			try {
				set_auto_launch(enabled);
			} catch (const std::exception& error) {		//メニューには、失敗を出す所が無い
				MessageBoxW(window_.handle(), wide(error.what()).c_str(), L"Memoria", MB_OK | MB_ICONWARNING);
			}
		},
		.quit = [this] { quit(); },
	};
}

//WebView2 の呼び戻しの中では待てないので、時間のかかることと、画面を消すことは後に回す
WebPageEvents DesktopApp::page_events() {
	return {
		.on_loaded = [this] { show_page(); },
		.on_unreachable = [this] {
			show_notice(NoticeKind::server_silent, {});
			supervisor_.watch();
		},
		.on_failed = [this](NoticeKind kind, const std::string& detail) { window_.post([this, kind, detail] { drop_page(kind, detail); }); },
		.on_message = [this](const std::string& json) {
			const std::optional<BridgeRequest> request = read_bridge_request(json);
			if (!request) {
				log_.warn("ignored a message the page sent in an unknown form");
				return;
			}
			answer_bridge_request(*request, bridge_actions(), [this](const std::string& answer) {
				if (page_) page_->send(answer);
			});
		},
		.on_outside = [this](const std::string& url) { window_.post([this, url] { open_outside(url); }); },
		.on_title = [this](const std::wstring& title) { window_.set_title(title); },
	};
}

BridgeActions DesktopApp::bridge_actions() {
	return {
		.auto_launch = [this] { return starts_at_login(program_); },
		.set_auto_launch = [this](bool enabled) { set_auto_launch(enabled); },
		.server_port = [this] { return own_.port(); },
		.hide = [this] { hide_window(); },
		.quit = [this] { window_.post([this] { quit(); }); },
		.find_wifi = [this](const BridgeActions::WifiFound& found) {
			const bool is_accepted = workers_.submit([this, found] {
				const std::optional<server::wifi::Wifi> wifi = server::wifi::current_wifi(*is_ending_);
				window_.post([found, wifi] { found(wifi); });
			});
			if (!is_accepted) found(std::nullopt);
		},
	};
}

void DesktopApp::server_is_ready() {
	if (*is_ending_) return;
	is_ready_ = true;
	if (!tray_.is_shown()) tray_.show();
	if (page_) page_->retry();		//つながらなくなった画面を、開き直す
	else if (wants_window_) open_window();
	else log_.info("staying in the tray (--hidden)");
}

void DesktopApp::server_is_silent(NoticeKind kind, const std::string& detail) {
	if (*is_ending_) return;
	if (!tray_.is_shown()) tray_.show();
	show_notice(kind, detail);
	if (wants_window_) window_.show();
}

void DesktopApp::open_window() {
	wants_window_ = true;
	window_.show();
	if (is_ready_) ensure_page();
}

void DesktopApp::hide_window() {
	remember_placement();
	window_.hide();
}

void DesktopApp::ensure_page() {
	if (page_) return;
	show_notice(NoticeKind::connecting, {});
	page_ = std::make_unique<WebPage>(window_.handle(), own_, WebPageOptions{ folder_ / "WebView2", bridge_script(own_), own_.page("/"), options_.has_devtools }, page_events());
}

void DesktopApp::show_page() {
	window_.set_notice({});
	if (page_) {
		page_->fill(window_.inside());
		page_->set_visible(window_.is_visible() && !window_.is_minimized());
		if (GetForegroundWindow() == window_.handle()) page_->focus();
	}
	check_in_once();
}

void DesktopApp::show_notice(NoticeKind kind, const std::string& detail) {
	window_.set_notice(notice_text(kind, own_, detail));
	if (page_) page_->set_visible(false);
}

void DesktopApp::drop_page(NoticeKind kind, const std::string& detail) {
	log_.error("the page cannot be shown: " + detail);
	page_.reset();		//次に「Memoria を開く」を選ぶと、作り直す
	show_notice(kind, detail);
}

//いまの WiFi で、作業場所にいるかを確かめる。起動して最初に画面が出たときに 1 度だけ
void DesktopApp::check_in_once() {
	if (std::exchange(has_checked_in_, true)) return;
	workers_.submit([this] {
		try {
			const std::optional<std::string> place = check_in_by_wifi(own_.port(), server::wifi::current_wifi(*is_ending_), is_ending_);
			if (place) log_.info("checked in by WiFi: " + *place);
		} catch (const std::exception& error) {
			log_.info(std::string("skipped the WiFi check-in: ") + error.what());
		}
	});
}

void DesktopApp::open_outside(const std::string& url) {
	try {
		open_in_browser(url);
	} catch (const std::exception& error) {
		log_.warn(error.what());
	}
}

void DesktopApp::set_auto_launch(bool enabled) {
	set_starts_at_login(program_, enabled);
	log_.info(enabled ? "starts at login" : "does not start at login");
}

void DesktopApp::remember_placement() {
	std::ofstream file(folder_ / kPlacementFile, std::ios::binary | std::ios::trunc);
	file << write_placement(window_.placement());
	if (!file.flush()) log_.warn("cannot remember the size of the window");
}

void DesktopApp::finish(std::chrono::milliseconds patience) {
	*is_ending_ = true;
	tray_.remove();
	window_.hide();
	page_.reset();
	supervisor_.stop(patience);
	log_.flush();
}

void DesktopApp::quit() {
	if (*is_ending_) return;
	remember_placement();
	finish(kServerPatience);
	MainWindow::quit();
}

}
