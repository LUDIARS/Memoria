// Domain: activity-tracking
#include "steam/vdf.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <portus/util.hpp>

namespace memoria::server::steam {

using portus::Json;

namespace {

constexpr int kMaxDepth = 100;

//text[at] は開きの引用符。読み終わりの次の位置を at に入れる
std::string read_quoted(std::string_view text, std::size_t& at) {
	std::string out;
	for (++at; at < text.size() && text[at] != '"'; ++at) {
		if (text[at] == '\\' && at + 1 < text.size()) ++at;
		out += text[at];
	}
	++at;
	return out;
}

std::vector<std::string> tokens_of(std::string_view text) {
	std::vector<std::string> tokens;
	for (std::size_t at = 0; at < text.size();) {
		const char c = text[at];
		if (text.substr(at, 2) == "//") {
			at = std::min(text.find('\n', at), text.size());
		} else if (c == '"') {
			tokens.push_back(read_quoted(text, at));
		} else {
			if (c == '{' || c == '}') tokens.emplace_back(1, c);
			++at;
		}
	}
	return tokens;
}

Json read_object(const std::vector<std::string>& tokens, std::size_t& at, int depth) {
	if (depth > kMaxDepth) throw std::runtime_error("the VDF file is nested too deeply");
	Json object = Json::object();
	while (at < tokens.size()) {
		const std::string& key = tokens[at++];
		if (key == "}" || at == tokens.size()) break;
		if (tokens[at] == "{") {
			++at;
			object.set(key, read_object(tokens, at, depth + 1));
		} else {
			object.set(key, tokens[at++]);
		}
	}
	return object;
}

}

Json parse_vdf(std::string_view text) {
	const std::vector<std::string> tokens = tokens_of(text);
	std::size_t at = 0;
	return read_object(tokens, at, 0);
}

const Json& at_any_case(const Json& object, std::string_view key) {
	static const Json kNone;
	const std::string wanted = portus::to_lower(key);
	const auto& members = object.members();
	const auto found = std::ranges::find_if(members, [&](const auto& member) { return portus::to_lower(member.first) == wanted; });
	return found == members.end() ? kNone : found->second;
}

}
