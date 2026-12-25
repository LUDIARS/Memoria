// Domain: books
//国会図書館の答え
#include <stdexcept>

#include "../fuzz_input.hpp"
#include "books/sources/ndl.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	try {
		(void)books::read_ndl_answer(fuzz::utf8(data, size));
	} catch (const std::runtime_error&) {		//読めない XML
	}
	return 0;
}
