// Domain: concordia-integration
#include "blackbox/fingerprint.hpp"

#include <portus/json.hpp>

#include "test.hpp"

using memoria::server::blackbox::canonical_json;
using memoria::server::blackbox::rule_fingerprint;
using portus::Json;

//期待値は Node 22 で fingerprint.ts を動かした出力
TEST(canonical_sorts_keys, "canonical_json: キーを並べ替え、配列の順は保つ") {
	CHECK_STR(canonical_json(Json::parse(R"({"b":[3,1,{"z":1,"a":null}],"a":1.50})")), R"({"a":1.5,"b":[3,1,{"a":null,"z":1}]})");
}

TEST(canonical_index_keys, "canonical_json: 配列添字の形のキーは JS と同じく先頭に来る") {
	CHECK_STR(canonical_json(Json::parse(R"({"b":1,"10":2,"9":3,"01":4})")), R"({"9":3,"10":2,"01":4,"b":1})");
}

TEST(canonical_utf16_order, "canonical_json: キーは UTF-16 の順 (U+FF21 は絵文字より後ろ)") {
	CHECK_STR(canonical_json(Json::parse(R"({"\uff21":1,"\ud83d\ude00":2,"\u65e5":3})")), "{\"\u65e5\":3,\"\U0001F600\":2,\"\uFF21\":1}");
}

TEST(fingerprint_ignores_key_order, "rule_fingerprint: 書いた順が違っても同じ指紋") {
	const std::string a = rule_fingerprint(Json::parse(R"({"op":"cmp","field":"rain","value":0.5})"), Json::parse("true"));
	const std::string b = rule_fingerprint(Json::parse(R"({"value":0.5,"field":"rain","op":"cmp"})"), Json::parse("true"));
	CHECK_STR(a, b);
	CHECK_STR(a, R"({"output":true,"when":{"field":"rain","op":"cmp","value":0.5}})");
}
