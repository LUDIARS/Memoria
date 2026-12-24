// Domain: native-foundation
#include "js/coerce.hpp"
#include "js/text.hpp"

#include <cmath>

#include "test.hpp"

using namespace memoria::server;
using portus::Json;

//期待値は Node 22 の String(x) / Number(x)
TEST(js_to_string, "String(x): 配列・オブジェクト・数") {
	CHECK_STR(js::to_string(Json::parse("[1,null,[2,3],\"a\",{}]")), "1,,2,3,a,[object Object]");
	CHECK_STR(js::to_string(Json(1e21)), "1e+21");
	CHECK_STR(js::to_string(Json(-0.0)), "0");
	CHECK_STR(js::to_string(Json(true)), "true");
	CHECK_STR(js::to_string(Json()), "null");
}

TEST(js_to_number, "Number(x): 文字列・配列・null") {
	CHECK_EQ(js::to_number(Json(" 0x10 ")), 16);
	CHECK_EQ(js::to_number(Json("")), 0);
	CHECK_EQ(js::to_number(Json()), 0);
	CHECK_EQ(js::to_number(Json::parse("[7]")), 7);
	CHECK(std::isnan(js::to_number(Json::parse("{}"))));
	CHECK(std::isnan(js::to_number(Json("7px"))));
}

TEST(js_truthy, "真と見なすもの") {
	for (const char* text : { "\"0\"", "[]", "{}", "-1", "true" }) CHECK(js::truthy(Json::parse(text)));
	for (const char* text : { "\"\"", "0", "null", "false" }) CHECK(!js::truthy(Json::parse(text)));
}

TEST(js_slice_units, "slice: UTF-16 の単位で数え、文字を割らない") {
	CHECK_STR(js::slice_units("aあ\U0001F600b", 3), "aあ");
	CHECK_STR(js::slice_units("aあ\U0001F600b", 4), "aあ\U0001F600");
	CHECK_STR(js::slice_units("ab", 9), "ab");
}
