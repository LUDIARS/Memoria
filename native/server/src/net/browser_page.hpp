// Domain: public-web-access
#pragma once
//ブラウザを名乗って、公開のページを 1 つ取る。ページ情報とドメインの辞書が使う
//  どんなページでも頭だけあれば足りるので、大きすぎるものは途中で切る
#include <chrono>
#include <string>
#include <string_view>

#include <portus/http_message.hpp>

#include "net/patience.hpp"
#include "net/public_hop.hpp"

namespace memoria::server::net {

struct BrowserPage {
	int status = 0;
	std::string content_type;
	bool is_html = false;		//見出しが HTML と言っているか
	std::string html;			//2xx の HTML だけ。UTF-8 に直したもの
	portus::Headers headers;

	[[nodiscard]] bool is_ok() const { return status >= 200 && status < 300; }
	//見出しの値を UTF-8 で。無ければ空
	[[nodiscard]] std::string header(std::string_view lower_name) const;
};

//ページ情報とドメインの辞書を作らないもの。空の名前と、この端末自身 (server/domain-catalog.ts の shouldSkipDomain)
[[nodiscard]] bool is_own_host(std::string_view host);

//失敗は FetchError か LookupError。本体が終わるための打ち切りは runtime::Stopped
[[nodiscard]] BrowserPage fetch_browser_page(const std::string& url, std::chrono::milliseconds timeout, const CancelFlag& cancel, const PublicNetwork& network = {});

}
