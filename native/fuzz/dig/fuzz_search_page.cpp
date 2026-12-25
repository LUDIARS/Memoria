// Domain: feed-ingestion
//検索の結果のページと、調べものの返事
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "dig/reply.hpp"
#include "dig/web_search.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr std::size_t kMostResults = 10;
	const std::string text = fuzz::utf8(data, size);
	fuzz::require(dig::read_duckduckgo(text).items().size() <= kMostResults, "結果が 10 件を超えた");
	fuzz::require(dig::read_bing(text).items().size() <= kMostResults, "結果が 10 件を超えた");
	for (portus::Json (*read)(const std::string& reply) : { dig::read_preview, dig::read_research }) {
		try {
			(void)read(text).dump();
		} catch (const std::runtime_error&) {		//読めない返事
		}
	}
	return 0;
}
