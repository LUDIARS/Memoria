// Domain: release-watch
//更新を知らせるフィードと、説明のページ
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "release_watch/fetch_releases.hpp"
#include "release_watch/text.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string body = fuzz::utf8(data, size);
	const release_watch::Source source{ .id = "s", .name = "s", .kind = "rss", .url = "https://feed.test/x.xml", .notes_url = std::nullopt, .include_pattern = std::nullopt };
	try {
		(void)release_watch::read_feed(source, body);
	} catch (const std::runtime_error&) {		//読めないフィード
	}
	fuzz::require(portus::utf8_valid(release_watch::close_up_lines(release_watch::strip_html(body))), "読める文字が UTF-8 でない");
	return 0;
}
