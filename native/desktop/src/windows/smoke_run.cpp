// Domain: plugin-framework
#include "smoke_run.hpp"

#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include <windows.h>

#include <memoria/shared/env.hpp>
#include <memoria/shared/program_path.hpp>
#include <portus/json.hpp>

#include "main_window.hpp"
#include "page_address.hpp"
#include "page_bridge.hpp"
#include "server_supervisor.hpp"
#include "smoke_folder.hpp"
#include "web_page.hpp"

namespace memoria::desktop {

using portus::Json;

namespace {

using namespace std::chrono_literals;

constexpr UINT kTimeLimitMs = 90'000;
constexpr std::chrono::milliseconds kServerPatience = 15s;
//window.memoria.getAutoLaunch を呼び、答えが来たら #desktop を見せる画面 (ui/assets/settings.js)
constexpr const char* kPage = "/ui/settings/privacy";
constexpr const char* kCalls = "getAutoLaunch,getCurrentWifiInfo,getServerPort,hide,quit,setAutoLaunch";

constexpr const char* kLook = R"JS((async () => {
	const smoke = {};
	try {
		const desktop = window.memoria;
		smoke.calls = Object.keys(desktop).sort().join();
		smoke.port = await desktop.getServerPort();
		smoke.autoLaunch = await desktop.setAutoLaunch(1);
		smoke.wifi = (await desktop.getCurrentWifiInfo()).ssid;
		const panel = document.querySelector('#desktop');
		for (let look = 0; look < 40 && panel.hidden; ++look) await new Promise((done) => setTimeout(done, 100));
		smoke.panel = !panel.hidden;
	} catch (error) {
		smoke.error = String(error);
	}
	window.chrome.webview.postMessage({ smoke });
})();)JS";

//本体が起動してすぐに外へ聞きに行く相手は、誰も待っていない所へ向ける
constexpr const wchar_t* kNowhere = L"http://127.0.0.1:9";
constexpr const wchar_t* kOutsideServices[] = { L"MEMORIA_YAHOO_TRANSIT_BASE", L"MEMORIA_HEARTRAILS_BASE", L"MEMORIA_GITHUB_API_BASE", L"MEMORIA_OPEN_METEO_BASE", L"MEMORIA_DISCORD_API_BASE" };

void prepare_environment(const std::filesystem::path& folder) {
	//本体は作業フォルダの .env.secrets を読むので、空のフォルダで動かす
	_wputenv_s(L"MEMORIA_SERVER_DIR", (folder / "server").c_str());
	_wputenv_s(L"MEMORIA_DATA", (folder / "data").c_str());
	_wputenv_s(L"MEMORIA_MQTT_BROKER", L"off");
	for (const wchar_t* const service : kOutsideServices) _wputenv_s(service, kNowhere);
}

class SmokeRun {
public:
	SmokeRun(const portus::Logger& log, int port, const std::filesystem::path& folder)
		: log_(log), own_(port), folder_(folder), window_(WindowPlacement{ { 0, 0, 1200, 800 }, kPlainDpi, false }, quiet_events()),
		  supervisor_(port, find_server(shared::read_env, shared::program_path()), log,
			  { .on_ready = [this] { window_.post([this] { open_page(); }); },
				  .on_silent = [this](NoticeKind, const std::string& detail) { window_.post([this, detail] { fail("the server does not answer. " + detail); }); } }) {}

	//失敗の理由。最後まで確かめて、全部が思ったとおりのときだけ nullopt
	[[nodiscard]] std::optional<std::string> run() {
		supervisor_.start();
		const UINT_PTR timer = SetTimer(nullptr, 0, kTimeLimitMs, [](HWND, UINT, UINT_PTR, DWORD) { MainWindow::quit(); });
		MainWindow::run_messages();
		KillTimer(nullptr, timer);
		page_.reset();
		supervisor_.stop(kServerPatience);
		if (failure_) return failure_;
		if (!is_passed_) return "timed out while " + step_;
		if (!supervisor_.started_server()) return "another server was already on the port";
		const std::optional<DWORD> code = supervisor_.server_exit_code();
		if (code != DWORD{ 0 }) return "the server did not stop cleanly (exit code " + (code ? std::to_string(*code) : std::string("unknown")) + ")";
		return std::nullopt;
	}

private:
	[[nodiscard]] static MainWindowEvents quiet_events() {
		return { [] {}, [] {}, [] {}, [](bool) {}, [] {}, [](WPARAM, LPARAM) {}, [] {}, [] {} };
	}

	void begin(const std::string& step) {
		step_ = step;
		log_.info("smoke: " + step);
	}

	void fail(const std::string& reason) {
		if (!failure_ && !is_passed_) failure_ = reason;
		MainWindow::quit();
	}

	void open_page() {
		begin("opening " + own_.page(kPage));
		page_ = std::make_unique<WebPage>(window_.handle(), own_, WebPageOptions{ folder_ / "WebView2", bridge_script(own_), own_.page(kPage), false },
			WebPageEvents{
				.on_loaded = [this] { look_at_page(); },
				.on_unreachable = [this] { fail("the page cannot reach the server"); },
				.on_failed = [this](NoticeKind, const std::string& detail) { fail("WebView2 failed. " + detail); },
				.on_message = [this](const std::string& json) { receive(json); },
				.on_outside = [this](const std::string& url) { check_outside(url); },
				.on_title = [](const std::wstring&) {},
			});
		page_->set_visible(true);
	}

	void look_at_page() {
		if (std::exchange(has_looked_, true)) return;
		begin("calling window.memoria");
		page_->run_script(kLook);
	}

	void receive(const std::string& json) {
		if (const std::optional<BridgeRequest> request = read_bridge_request(json)) {
			answer_bridge_request(*request, bridge_actions(), [this](const std::string& answer) { page_->send(answer); });
			return;
		}
		const Json seen = Json::parse(json).at("smoke");
		const Json wanted = Json::object({ { "calls", kCalls }, { "port", own_.port() }, { "autoLaunch", true }, { "wifi", "smoke" }, { "panel", true } });
		if (seen != wanted) {
			fail("the page saw " + seen.dump() + " instead of " + wanted.dump());
			return;
		}
		//名前が違うだけで同じ本体を指す番地でも、窓は動かず、ブラウザ行きになる
		begin("leaving for another address");
		page_->run_script("location.href = " + portus::json_quote(outside_url()));
	}

	void check_outside(const std::string& url) {
		if (step_ != "leaving for another address" || url != outside_url()) {
			fail("an unexpected address was sent to the browser: " + url);
			return;
		}
		is_passed_ = !failure_;
		begin("stopping the server");
		MainWindow::quit();
	}

	[[nodiscard]] std::string outside_url() const { return "http://127.0.0.1:" + std::to_string(own_.port()) + "/outside"; }

	//答えは決めておき、自動起動の登録には触らない
	[[nodiscard]] BridgeActions bridge_actions() {
		return {
			.auto_launch = [this] { return is_auto_; },
			.set_auto_launch = [this](bool enabled) { is_auto_ = enabled; },
			.server_port = [this] { return own_.port(); },
			.hide = [] {},
			.quit = [] {},
			.find_wifi = [](const BridgeActions::WifiFound& found) { found(server::wifi::Wifi{ "smoke", std::nullopt }); },
		};
	}

	portus::Logger log_;
	OwnAddress own_;
	std::filesystem::path folder_;
	std::string step_ = "waiting for the server";
	std::optional<std::string> failure_;
	bool is_passed_ = false;		//最後の確かめまで通った
	bool has_looked_ = false;
	bool is_auto_ = false;
	std::unique_ptr<WebPage> page_;
	MainWindow window_;
	ServerSupervisor supervisor_;
};

}

int run_smoke(portus::Logger& log) {
	std::optional<std::string> failure;
	try {
		const SmokeFolder folder;
		prepare_environment(folder.path());
		failure = SmokeRun(log, free_port(), folder.path()).run();
	} catch (const std::exception& error) {
		failure = error.what();
	}
	if (failure) log.error("smoke: FAILED — " + *failure);
	else log.info("smoke: ok");
	log.flush();
	return failure ? EXIT_FAILURE : EXIT_SUCCESS;
}

}
