// Domain: plugin-framework
//WebView2 を起こし、設定を掛けて、出来事を見張る
#include "web_page_state.hpp"

#include <utility>

#include "wide_text.hpp"
#include "windows_error.hpp"

namespace memoria::desktop {

namespace {

constexpr COREWEBVIEW2_COLOR kBackground{ 0xff, 0xfa, 0xfb, 0xfd };		//画面の下地 (#fafbfd)
const HRESULT kNoRuntime = HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);

}

WebPage::State::State(HWND parent_window, OwnAddress own_address, WebPageOptions page_options, WebPageEvents page_events)
	: parent(parent_window), own(std::move(own_address)), options(std::move(page_options)), events(std::move(page_events)), wanted_url(options.first_url) {}

void WebPage::State::start() {
	const auto made = com_callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
		[weak = weak_from_this()](HRESULT result, ICoreWebView2Environment* made_environment) -> HRESULT {
			const std::shared_ptr<State> self = weak.lock();
			if (!self || self->is_closed) return S_OK;
			if (FAILED(result) || made_environment == nullptr) {
				self->fail(result == kNoRuntime ? NoticeKind::no_webview : NoticeKind::page_broken, result);
				return S_OK;
			}
			self->environment = made_environment;
			self->make_controller();
			return S_OK;
		});
	const HRESULT result = CreateCoreWebView2EnvironmentWithOptions(nullptr, options.data_folder.c_str(), nullptr, made.Get());
	if (FAILED(result)) fail(result == kNoRuntime ? NoticeKind::no_webview : NoticeKind::page_broken, result);
}

void WebPage::State::close() {
	if (std::exchange(is_closed, true)) return;
	if (controller) controller->Close();
	view.Reset();
	controller.Reset();
	environment.Reset();
}

void WebPage::State::fail(NoticeKind kind, HRESULT reason) {
	events.on_failed(kind, FAILED(reason) ? describe_windows_code(static_cast<DWORD>(reason)) : std::string());
}

void WebPage::State::navigate(const std::string& url) {
	if (!view) return;		//用意ができたときに wanted_url を開く
	const HRESULT result = view->Navigate(wide(url).c_str());
	if (FAILED(result)) fail(NoticeKind::page_broken, result);
}

void WebPage::State::make_controller() {
	const auto made = com_callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
		[weak = weak_from_this()](HRESULT result, ICoreWebView2Controller* made_controller) -> HRESULT {
			const std::shared_ptr<State> self = weak.lock();
			if (!self || self->is_closed) {
				if (made_controller != nullptr) made_controller->Close();
				return S_OK;
			}
			if (FAILED(result) || made_controller == nullptr) {
				self->fail(NoticeKind::page_broken, result);
				return S_OK;
			}
			self->adopt(made_controller);
			return S_OK;
		});
	const HRESULT result = environment->CreateCoreWebView2Controller(parent, made.Get());
	if (FAILED(result)) fail(NoticeKind::page_broken, result);
}

void WebPage::State::adopt(ICoreWebView2Controller* made) {
	controller = made;
	const HRESULT result = controller->get_CoreWebView2(view.ReleaseAndGetAddressOf());
	if (FAILED(result) || !view) {
		fail(NoticeKind::page_broken, result);
		return;
	}
	RECT inside{};
	GetClientRect(parent, &inside);
	controller->put_Bounds(inside);
	controller->put_IsVisible(is_visible ? TRUE : FALSE);
	if (const auto newer = newer_interface<ICoreWebView2Controller2>(controller, IID_ICoreWebView2Controller2)) newer->put_DefaultBackgroundColor(kBackground);
	apply_settings();
	watch_navigation();
	watch_page();
	add_script();
}

//Electron 版の窓に合わせる (メニュー・右クリック・再読み込みのキー・拡大・左下の番地の表示は無い)
void WebPage::State::apply_settings() {
	const BOOL for_developers = options.has_devtools ? TRUE : FALSE;
	ComPtr<ICoreWebView2Settings> settings;
	if (FAILED(view->get_Settings(settings.GetAddressOf())) || !settings) return;
	settings->put_AreDevToolsEnabled(for_developers);
	settings->put_AreDefaultContextMenusEnabled(for_developers);
	settings->put_AreHostObjectsAllowed(FALSE);
	settings->put_IsStatusBarEnabled(FALSE);
	settings->put_IsZoomControlEnabled(FALSE);
	if (const auto newer = newer_interface<ICoreWebView2Settings3>(settings, IID_ICoreWebView2Settings3)) newer->put_AreBrowserAcceleratorKeysEnabled(for_developers);
	if (const auto newer = newer_interface<ICoreWebView2Settings4>(settings, IID_ICoreWebView2Settings4)) {
		newer->put_IsGeneralAutofillEnabled(FALSE);
		newer->put_IsPasswordAutosaveEnabled(FALSE);
	}
	if (const auto newer = newer_interface<ICoreWebView2Settings6>(settings, IID_ICoreWebView2Settings6)) newer->put_IsSwipeNavigationEnabled(FALSE);
}

void WebPage::State::add_script() {
	const auto added = com_callback<ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler>(IID_ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler,
		[weak = weak_from_this()](HRESULT result, LPCWSTR) -> HRESULT {
			const std::shared_ptr<State> self = weak.lock();
			if (!self || self->is_closed) return S_OK;
			if (FAILED(result)) report_failure("window.memoria cannot be added", describe_windows_code(static_cast<DWORD>(result)).c_str());
			self->navigate(self->wanted_url);		//差し込みが済んでから開かないと、最初の画面に window.memoria が無い
			return S_OK;
		});
	const HRESULT result = view->AddScriptToExecuteOnDocumentCreated(wide(options.script).c_str(), added.Get());
	if (FAILED(result)) fail(NoticeKind::page_broken, result);
}

}
