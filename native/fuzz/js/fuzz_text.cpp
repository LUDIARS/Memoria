// Domain: native-foundation
//時刻・数・文字の直し方 (どの口の入力にも使う)
#include "../fuzz_input.hpp"
#include "diary/stored_time.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "js/lower_case.hpp"
#include "js/nfkc.hpp"
#include "js/parse_float.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	constexpr std::size_t kUnits = 5;
	const std::string text = fuzz::utf8(data, size);
	if (const auto iso = js::as_iso_time(text)) fuzz::require(js::as_iso_time(*iso) == iso, "直した時刻を読み直すと変わる");
	(void)js::parse_utc(text);
	(void)js::parse_float(text);
	(void)diary::parse_stored_time(text);
	(void)diary::local_hour(text);
	(void)diary::shown_clock(text);
	(void)diary::written_clock(text);
	for (const std::string& changed : { js::to_lower_case(text), js::nfkc(text), js::slice_units(text, kUnits), js::last_units(text, kUnits), js::single_spaced(text), js::collapse_whitespace(text) }) {
		fuzz::require(portus::utf8_valid(changed), "直した文が UTF-8 でない");
	}
	return 0;
}
