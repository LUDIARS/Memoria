// Domain: memo-and-diary
#pragma once
//ページの HTML と題名を取る (server/lib/fetch-page.ts)
#include <chrono>
#include <string>

#include "bookmarks/saver.hpp"
#include "net/patience.hpp"
#include "net/public_hop.hpp"

namespace memoria::server::bookmarks {

//失敗は net::FetchError か net::LookupError、HTML でなければ net::UnsupportedContent。cancel で打ち切れば runtime::Stopped
[[nodiscard]] FetchedPage fetch_page(const std::string& url, const net::CancelFlag& cancel = {}, const net::PublicNetwork& network = {},
	std::chrono::milliseconds timeout = std::chrono::seconds(30));

//最初の <title> の中身。空白は 1 つにまとめる
[[nodiscard]] std::string page_title(std::string_view html);

}
