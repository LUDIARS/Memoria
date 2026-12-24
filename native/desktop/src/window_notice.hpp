// Domain: plugin-framework
#pragma once
//画面を出せない間、窓に出しておく文
#include <string>

#include "page_address.hpp"

namespace memoria::desktop {

enum class NoticeKind {
	connecting,			//本体が起きるのを待っている
	server_missing,		//本体が見つからず、動いてもいない
	server_silent,		//起こしたが答えない、または止まった
	no_webview,			//WebView2 の Runtime が入っていない
	page_broken,		//WebView2 が起きない・落ちた
};

//detail は、分かっている理由 (無ければ空)
[[nodiscard]] std::string notice_text(NoticeKind kind, const OwnAddress& own, const std::string& detail);

}
