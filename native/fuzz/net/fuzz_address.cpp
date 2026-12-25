// Domain: public-web-access
//よそのページと利用者が書いた番地
#include <string>

#include "../fuzz_input.hpp"
#include "browsing/page_address.hpp"
#include "net/declared_charset.hpp"
#include "net/ip_address.hpp"
#include "net/web_url.hpp"
#include "release_watch/release.hpp"
#include "repo_watch/repo_input.hpp"
#include "tabula/saved_page.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string text = fuzz::utf8(data, size);
	const auto [first, second] = fuzz::halves(text);
	const net::WebUrl page = net::parse_web_url("https://page.test/a/b?c=d").value();
	(void)net::resolve_web_url(text, page);
	(void)net::host_name_of(text);
	(void)net::declared_charset(first, second);
	if (const auto base = net::parse_web_url(first)) (void)net::resolve_web_url(second, *base);
	if (const auto address = net::parse_ip_address(std::string(first))) {
		const std::string shown = net::ip_address_text(*address);
		fuzz::require(net::parse_ip_address(shown) == address, "番地を文字にして読み直すと変わる");
		(void)net::is_public_address(*address);
	}
	(void)browsing::host_of(text);
	(void)browsing::first_path_segment(text);
	(void)release_watch::parse_github_repo(text);
	(void)repo_watch::parse_repo_input(text);
	(void)tabula::chat_source_of(text);
	(void)tabula::is_notion_url(text);
	(void)tabula::notion_page_id(text);
	return 0;
}
