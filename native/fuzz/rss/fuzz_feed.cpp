// Domain: feed-ingestion
//よその RSS と Atom、フィードを探すページ
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "rss/discover.hpp"
#include "rss/parse_feed.hpp"
#include "rss/text.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string body = fuzz::utf8(data, size);
	try {
		for (const rss::FeedArticle& article : rss::parse_feed(body).articles) {
			fuzz::require(portus::utf8_valid(article.guid) && portus::utf8_valid(article.title), "記事の印か題が UTF-8 でない");
			(void)article.meta.dump();
		}
	} catch (const std::runtime_error&) {		//読めないフィード
	}
	(void)rss::find_feeds(body, net::parse_web_url("https://site.test/").value());
	(void)rss::first_image(body);
	try {
		fuzz::require(portus::utf8_valid(rss::strip_html(body)), "読める文字が UTF-8 でない");
	} catch (const std::runtime_error&) {		//Unicode に無い番号の参照
	}
	return 0;
}
