// Domain: plugin-framework
#include "window_notice.hpp"

namespace memoria::desktop {

namespace {

std::string with_detail(std::string text, const std::string& detail) {
	if (!detail.empty()) text += "\n\n" + detail;
	return text;
}

}

std::string notice_text(NoticeKind kind, const OwnAddress& own, const std::string& detail) {
	const std::string address = own.page("/");
	switch (kind) {
	case NoticeKind::connecting: return "Memoria を開いています…";
	case NoticeKind::server_missing: return with_detail("Memoria の本体が動いていません。\n本体が動き始めたら、自動で開きます。", detail);
	case NoticeKind::server_silent: return with_detail("Memoria の本体から返事がありません。\nつながりしだい、自動で開きます。", detail);
	case NoticeKind::no_webview:
		return with_detail("この PC に Microsoft Edge WebView2 Runtime が入っていないので、画面を出せません。\n入れてから開き直すか、ブラウザで " + address + " を開いてください。", detail);
	case NoticeKind::page_broken: return with_detail("画面を出せませんでした。\nトレイの「Memoria を開く」でもう一度試すか、ブラウザで " + address + " を開いてください。", detail);
	}
	return {};
}

}
