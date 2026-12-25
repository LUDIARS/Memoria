// Domain: spending-log
//Quaestor の答えと、設定に書いた番地
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "spending_log/contract.hpp"
#include "spending_log/loopback_url.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string text = fuzz::utf8(data, size);
	try {
		const portus::Json checked = spending_log::check_export(portus::Json::parse(text));
		fuzz::require(spending_log::check_export(checked) == checked, "確かめた答えを、もう一度確かめると変わる");
	} catch (const std::exception&) {		//形の違う答え
	}
	try {
		(void)spending_log::parse_loopback_url(text, { .not_a_url = "a", .not_http = "b", .not_loopback = "c" });
	} catch (const std::runtime_error&) {		//この端末でない番地
	}
	return 0;
}
