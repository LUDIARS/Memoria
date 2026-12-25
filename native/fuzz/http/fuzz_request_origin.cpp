// Domain: http-api
//要求の見出しと経路。行は、相手の番地・Host・Origin・X-Forwarded-Proto・Sec-Fetch-Site・Sec-Fetch-Mode の順
#include <array>

#include "../fuzz_input.hpp"
#include "http/request_path.hpp"
#include "http/same_machine.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	std::array<std::string, 6> lines;
	std::size_t count = 0;
	fuzz::for_each_line(fuzz::text(data, size), [&](std::string_view line) {
		if (count < lines.size()) lines[count++] = line;
	});
	const http::RequestOrigin request{ .remote_address = lines[0], .host = lines[1], .origin = lines[2], .forwarded_proto = lines[3], .fetch_site = lines[4], .fetch_mode = lines[5] };
	const http::MachineNames machine{};
	const bool is_same = http::is_same_machine(request, machine);
	const bool is_loopback = http::is_direct_loopback(request);
	(void)http::is_known_source(request, machine);
	(void)http::extension_origin(request);
	if (is_loopback) fuzz::require(is_same, "loopback からの要求を、この端末からとみなさない");
	fuzz::require(portus::utf8_valid(http::display_path(fuzz::text(data, size))), "見せる経路が UTF-8 でない");
	return 0;
}
