// Domain: public-web-access
//相手のサーバの応答 (状態行・見出し・本文)。頭の 1 バイトは、何バイトずつ届くか
#include <algorithm>
#include <cstring>
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "net/response_reader.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr std::size_t kMaxBody = 4096;
	if (size == 0) return 0;
	const std::size_t piece = std::size_t{ data[0] } + 1;
	std::string_view rest = fuzz::text(data + 1, size - 1);
	net::ResponseReader reader([&](char* buffer, std::size_t room) {
		const std::size_t count = std::min({ piece, room, rest.size() });
		std::memcpy(buffer, rest.data(), count);
		rest.remove_prefix(count);
		return count;
	});
	try {
		const portus::ResponseHead head = reader.read_head();
		net::BodyLimit limit(kMaxBody);
		limit.is_cut = data[0] % 2 == 0;
		fuzz::require(reader.read_body(head, limit).size() <= kMaxBody, "本文が上限を超えた");
	} catch (const std::runtime_error&) {		//読めない応答と、大きすぎる本文
	}
	return 0;
}
