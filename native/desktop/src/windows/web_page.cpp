// Domain: plugin-framework
#include "web_page.hpp"

#include <utility>

#include "com_callback.hpp"
#include "web_page_state.hpp"
#include "wide_text.hpp"

namespace memoria::desktop {

WebPage::WebPage(HWND parent, OwnAddress own, WebPageOptions options, WebPageEvents events)
	: state_(std::make_shared<State>(parent, std::move(own), std::move(options), std::move(events))) {
	state_->start();
}

WebPage::~WebPage() {
	state_->close();
}

void WebPage::retry() {
	state_->navigate(state_->wanted_url);
}

void WebPage::send(const std::string& json) {
	if (state_->view && state_->shows_own_page()) state_->view->PostWebMessageAsJson(wide(json).c_str());
}

void WebPage::run_script(const std::string& script) {
	if (state_->view) state_->view->ExecuteScript(wide(script).c_str(), nullptr);
}

void WebPage::fill(const RECT& inside) {
	if (!state_->controller) return;
	state_->controller->put_Bounds(inside);
	state_->controller->NotifyParentWindowPositionChanged();		//選択肢の一覧などを、窓に付いてこさせる
}

void WebPage::set_visible(bool visible) {
	state_->is_visible = visible;
	if (state_->controller) state_->controller->put_IsVisible(visible ? TRUE : FALSE);
}

void WebPage::focus() {
	if (state_->controller && state_->is_visible) state_->controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
}

}
