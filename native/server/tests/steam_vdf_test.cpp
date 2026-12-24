// Domain: activity-tracking
//ふつうのファイルは native/parity/cases/steam.mjs で Node 版と比べる。ここは、崩れた中身 (期待値は Node 版の parseVdf の結果)
#include "steam/vdf.hpp"

#include <string>

#include "test.hpp"

using namespace memoria::server;

TEST(vdf_broken, "VDF: 崩れていても読めた所までを返す") {
	CHECK_STR(steam::parse_vdf(R"(word "a" "b" // "x" "y"
		"c" { "d" "e\"f\\g" )").dump(), R"({"a":"b","c":{"d":"e\"f\\g"}})");
	CHECK_STR(steam::parse_vdf(R"("a" "b" "alone")").dump(), R"({"a":"b"})");
	CHECK_STR(steam::parse_vdf(R"("a" } "b" "c")").dump(), R"({"a":"}","b":"c"})");
	CHECK_STR(steam::parse_vdf(R"(} "a" "b")").dump(), "{}");
	CHECK_STR(steam::parse_vdf(R"("a" "開いたまま)").dump(), R"({"a":"開いたまま"})");
	CHECK_STR(steam::parse_vdf("").dump(), "{}");
}

TEST(vdf_too_deep, "VDF: 入れ子が深すぎれば失敗にする") {
	std::string deep;
	for (int i = 0; i < 100'000; ++i) deep += "\"a\"{";
	CHECK_THROWS(steam::parse_vdf(deep));
}
