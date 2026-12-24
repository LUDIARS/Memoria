// Domain: plugin-framework
//画面の移動・新しい窓・画面からの依頼・許可・落ちたとき
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include <windows.h>
//windows.h の後に置く
#include <objbase.h>

#include "web_page_state.hpp"
#include "wide_text.hpp"

namespace memoria::desktop {

namespace {

constexpr std::size_t kMaxMessageLetters = 16 * 1024;		//画面からの依頼は短い。大きいものは、写す前に捨てる

//WebView2 が渡す文字列 (CoTaskMemFree で返す)
class TakenText {
public:
	TakenText() = default;
	~TakenText() { CoTaskMemFree(text_); }
	TakenText(const TakenText&) = delete;
	TakenText& operator=(const TakenText&) = delete;

	[[nodiscard]] LPWSTR* out() { return &text_; }
	[[nodiscard]] std::wstring_view view() const { return text_ != nullptr ? std::wstring_view(text_) : std::wstring_view(); }

private:
	LPWSTR text_ = nullptr;
};

//この失敗のときだけ、本体が止まったとみなす。取り消しや、ファイルの保存に変わった移動も「失敗」で届く
bool means_unreachable(COREWEBVIEW2_WEB_ERROR_STATUS status) {
	switch (status) {
	case COREWEBVIEW2_WEB_ERROR_STATUS_CANNOT_CONNECT:
	case COREWEBVIEW2_WEB_ERROR_STATUS_SERVER_UNREACHABLE:
	case COREWEBVIEW2_WEB_ERROR_STATUS_TIMEOUT:
	case COREWEBVIEW2_WEB_ERROR_STATUS_CONNECTION_RESET:
	case COREWEBVIEW2_WEB_ERROR_STATUS_DISCONNECTED:
	case COREWEBVIEW2_WEB_ERROR_STATUS_HOST_NAME_NOT_RESOLVED:
		return true;
	default:
		return false;
	}
}

}

//State の関数 work を、WebPage が生きている間だけ呼ぶ
#define MEMORIA_WHILE_OPEN(work) \
	[weak = weak_from_this()](ICoreWebView2*, auto* arguments) -> HRESULT { \
		const std::shared_ptr<State> self = weak.lock(); \
		if (self && !self->is_closed) self->work(arguments); \
		return S_OK; \
	}

void WebPage::State::watch_navigation() {
	EventRegistrationToken unused{};		//画面と一緒に消えるので、外さない
	view->add_NavigationStarting(com_callback<ICoreWebView2NavigationStartingEventHandler>(IID_ICoreWebView2NavigationStartingEventHandler, MEMORIA_WHILE_OPEN(on_navigation_starting)).Get(), &unused);
	view->add_NavigationCompleted(com_callback<ICoreWebView2NavigationCompletedEventHandler>(IID_ICoreWebView2NavigationCompletedEventHandler, MEMORIA_WHILE_OPEN(on_navigation_completed)).Get(), &unused);
	view->add_NewWindowRequested(com_callback<ICoreWebView2NewWindowRequestedEventHandler>(IID_ICoreWebView2NewWindowRequestedEventHandler, MEMORIA_WHILE_OPEN(on_new_window)).Get(), &unused);
}

void WebPage::State::watch_page() {
	EventRegistrationToken unused{};
	view->add_WebMessageReceived(com_callback<ICoreWebView2WebMessageReceivedEventHandler>(IID_ICoreWebView2WebMessageReceivedEventHandler, MEMORIA_WHILE_OPEN(on_message)).Get(), &unused);
	view->add_PermissionRequested(com_callback<ICoreWebView2PermissionRequestedEventHandler>(IID_ICoreWebView2PermissionRequestedEventHandler, MEMORIA_WHILE_OPEN(on_permission)).Get(), &unused);
	view->add_ProcessFailed(com_callback<ICoreWebView2ProcessFailedEventHandler>(IID_ICoreWebView2ProcessFailedEventHandler, MEMORIA_WHILE_OPEN(on_process_failed)).Get(), &unused);
	view->add_DocumentTitleChanged(com_callback<ICoreWebView2DocumentTitleChangedEventHandler>(IID_ICoreWebView2DocumentTitleChangedEventHandler,
		[weak = weak_from_this()](ICoreWebView2* sender, IUnknown*) -> HRESULT {
			const std::shared_ptr<State> self = weak.lock();
			TakenText title;
			if (self && !self->is_closed && SUCCEEDED(sender->get_DocumentTitle(title.out()))) self->events.on_title(std::wstring(title.view()));
			return S_OK;
		}).Get(), &unused);
}

#undef MEMORIA_WHILE_OPEN

bool WebPage::State::shows_own_page() const {
	TakenText source;
	return view && SUCCEEDED(view->get_Source(source.out())) && own.owns(narrow(source.view()));
}

void WebPage::State::on_navigation_starting(ICoreWebView2NavigationStartingEventArgs* arguments) {
	TakenText address;
	if (FAILED(arguments->get_Uri(address.out()))) {
		arguments->put_Cancel(TRUE);
		return;
	}
	const std::string url = narrow(address.view());
	const Destination destination = destination_of(own, url);
	if (destination == Destination::stay) {
		wanted_url = url;
		return;
	}
	arguments->put_Cancel(TRUE);
	if (destination == Destination::browser) events.on_outside(url);
}

void WebPage::State::on_navigation_completed(ICoreWebView2NavigationCompletedEventArgs* arguments) {
	BOOL is_success = FALSE;
	arguments->get_IsSuccess(&is_success);
	COREWEBVIEW2_WEB_ERROR_STATUS status = COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN;
	arguments->get_WebErrorStatus(&status);
	if (!is_success && means_unreachable(status)) {
		events.on_unreachable();
		return;
	}
	TakenText shown;		//取り消した移動や、保存に変わった移動の番地は、次に開き直す番地にしない
	if (SUCCEEDED(view->get_Source(shown.out())) && own.owns(narrow(shown.view()))) wanted_url = narrow(shown.view());
	if (is_success) events.on_loaded();
	//本体が 4xx・5xx で答えた画面は「失敗」だが、理由は UNKNOWN で、その画面が出ている
	else if (status == COREWEBVIEW2_WEB_ERROR_STATUS_UNKNOWN && shows_own_page()) events.on_loaded();
}

void WebPage::State::on_new_window(ICoreWebView2NewWindowRequestedEventArgs* arguments) {
	arguments->put_Handled(TRUE);		//窓は増やさない
	TakenText address;
	if (FAILED(arguments->get_Uri(address.out()))) return;
	const std::string url = narrow(address.view());
	if (new_window_destination(url) == Destination::browser) events.on_outside(url);
}

void WebPage::State::on_message(ICoreWebView2WebMessageReceivedEventArgs* arguments) {
	TakenText source;
	if (FAILED(arguments->get_Source(source.out())) || !own.owns(narrow(source.view()))) return;
	TakenText json;
	if (FAILED(arguments->get_WebMessageAsJson(json.out())) || json.view().size() > kMaxMessageLetters) return;
	events.on_message(narrow(json.view()));
}

//通知や位置情報は、自分の画面からの頼みだけを WebView2 の確かめに任せる。中の枠 (地図など) からの頼みは断る
void WebPage::State::on_permission(ICoreWebView2PermissionRequestedEventArgs* arguments) {
	TakenText address;
	if (SUCCEEDED(arguments->get_Uri(address.out())) && own.owns(narrow(address.view()))) return;
	arguments->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
}

void WebPage::State::on_process_failed(ICoreWebView2ProcessFailedEventArgs* arguments) {
	COREWEBVIEW2_PROCESS_FAILED_KIND kind = COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED;
	arguments->get_ProcessFailedKind(&kind);
	if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED) events.on_failed(NoticeKind::page_broken, "WebView2 が終わってしまいました。");
	if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED) view->Reload();
	//描画の補助や、応答の遅れは、WebView2 が自分で立ち直る
}

}
