// Domain: native-foundation
//読み方の細かい所は native/parity/pattern-samples.mjs で V8 と比べる (llm.mjs … patterns)。ここは、よく使う形と、わざと変えた所
#include "js/regexp.hpp"

#include <stdexcept>
#include <string>

#include "test.hpp"

using memoria::server::js::RegExp;

namespace {

std::string refusal(const char* source) {
	try {
		(void)RegExp(source);
		return "";
	} catch (const std::invalid_argument& error) {
		return error.what();
	}
}

}

TEST(regexp_versions, "正規表現: 版の名前を選ぶ、よくある書き方") {
	CHECK(RegExp(R"(^v\d+\.\d+\.\d+$)").test("v1.22.333"));
	CHECK(!RegExp(R"(^v\d+\.\d+\.\d+$)").test("v1.22.333-rc1"));
	CHECK(RegExp("(?<!alpha)$").test("1.0 beta"));
	CHECK(!RegExp("(?<!alpha)$").test("1.0 alpha"));
	CHECK(RegExp("日本|LTS").test("2026.1 (LTS)"));
	CHECK(RegExp("^(a+)-\\1$").test("aa-aa"));
	CHECK(!RegExp("^(a+)-\\1$").test("aa-a"));
}

TEST(regexp_units, "正規表現: 文字は UTF-16 の単位で数える") {
	CHECK(RegExp("^.$").test("日"));
	CHECK(RegExp("^..$").test("😀"));
	CHECK(!RegExp("^.$").test("😀"));
}

TEST(regexp_refusal, "正規表現: 書き方が違えば、V8 と同じ文で断る") {
	CHECK_STR(refusal("(a"), "Invalid regular expression: /(a/: Unterminated group");
	CHECK_STR(refusal("a**"), "Invalid regular expression: /a**/: Nothing to repeat");
	CHECK_STR(refusal("[b-a]"), "Invalid regular expression: /[b-a]/: Range out of order in character class");
	CHECK(!refusal(std::string(1'000, '(').c_str()).empty());
}

TEST(regexp_effort, "正規表現: 手間が掛かりすぎる組み合わせは、待たせずに失敗にする") {
	CHECK_THROWS(RegExp("^(a+)+$").test(std::string(100, 'a') + "b"));
	for (const char* newer : { "(?i:a)", "(?-i:a)", "(?<n>a)|(?<n>b)" }) CHECK_THROWS(RegExp(newer));		//Node 24 からの書き方
	CHECK(RegExp("^a*$").test(std::string(100'000, 'a')));
}
