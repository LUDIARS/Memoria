// Domain: concordia-integration
#include "blackbox/fingerprint.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <utility>

namespace memoria::server::blackbox {

namespace {

using portus::Json;

//JS の Array.prototype.sort は文字列を UTF-16 の単位で比べる。UTF-8 のバイト順と食い違うのは
//U+10000 以上 (先頭バイト F0〜) と U+E000〜U+FFFF (EE・EF) の間だけで、UTF-16 では前者が先に来る
bool utf16_less(std::string_view a, std::string_view b) {
	const std::size_t n = std::min(a.size(), b.size());
	for (std::size_t i = 0; i < n; ++i) {
		const auto x = static_cast<unsigned char>(a[i]);
		const auto y = static_cast<unsigned char>(b[i]);
		if (x == y) continue;
		if (x >= 0xEE && y >= 0xEE && (x >= 0xF0) != (y >= 0xF0)) return x >= 0xF0;
		return x < y;
	}
	return a.size() < b.size();
}

//入れ子の深さは解析の上限 (Json::parse の max_depth) で抑えてある
Json sort_value(const Json& value) {
	if (value.is_array()) {
		Json::Array out;
		out.reserve(value.items().size());
		for (const Json& item : value.items()) out.push_back(sort_value(item));
		return Json(std::move(out));
	}
	if (value.is_object()) {
		Json::Object out;
		out.reserve(value.members().size());
		for (const Json::Member& member : value.members()) out.emplace_back(member.first, sort_value(member.second));
		std::sort(out.begin(), out.end(), [](const Json::Member& a, const Json::Member& b) { return utf16_less(a.first, b.first); });
		return Json::from_members(std::move(out));
	}
	return value;
}

}

std::string canonical_json(const Json& value) {
	return sort_value(value).dump();
}

std::string rule_fingerprint(const Json& when, const Json& output) {
	return canonical_json(Json::object({ { "when", when }, { "output", output } }));
}

}
