// Domain: native-foundation
//フィードと書誌の XML
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "xml/loose_parser.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string text = fuzz::utf8(data, size);
	for (const xml::Cdata cdata : { xml::Cdata::apart, xml::Cdata::as_text }) {
		try {
			(void)xml::parse_loose(text, cdata);
		} catch (const std::runtime_error&) {		//読めない形
		}
	}
	return 0;
}
