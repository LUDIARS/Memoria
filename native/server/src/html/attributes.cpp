// Domain: native-foundation
#include "html/attributes.hpp"

#include <cstddef>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "js/utf8.hpp"

namespace memoria::server::html {

namespace {

constexpr std::string_view kNameStartMarks = "()[]#@$.?:";
constexpr std::string_view kNameMarks = "-_:()[]#";

bool is_letter(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool starts_name(char c) {
	return is_letter(c) || kNameStartMarks.find(c) != std::string_view::npos;
}

bool continues_name(char c) {
	return is_letter(c) || (c >= '0' && c <= '9') || kNameMarks.find(c) != std::string_view::npos;
}

std::size_t skip_whitespace(std::string_view text, std::size_t at) {
	while (const std::size_t space = js::whitespace_at(text, at)) at += space;
	return at;
}

std::string_view drop_last_char(std::string_view text) {
	std::size_t end = text.size();
	while (end > 0 && (static_cast<unsigned char>(text[end - 1]) & 0xC0) == 0x80) --end;
	return text.substr(0, end > 0 ? end - 1 : 0);
}

//"= 値" を at から読む。無ければ値は空で、位置は動かない
std::pair<std::string_view, std::size_t> read_value(std::string_view text, std::size_t at) {
	const std::size_t equals = skip_whitespace(text, at);
	if (equals >= text.size() || text[equals] != '=') return { {}, at };
	const std::size_t start = skip_whitespace(text, equals + 1);
	if (start >= text.size()) return { {}, at };
	const bool quoted = text[start] == '"' || text[start] == '\'';
	if (quoted) {
		const std::size_t close = text.find(text[start], start + 1);
		if (close != std::string_view::npos) return { text.substr(start + 1, close - start - 1), close + 1 };
	}
	std::size_t end = start;
	while (end < text.size() && js::whitespace_at(text, end) == 0) end += js::char_at(text, end).bytes;
	std::string_view value = text.substr(start, end - start);
	//閉じていない引用符: Node 版は両端の 1 文字ずつを落とす
	if (quoted) value = value.size() > 1 ? drop_last_char(value.substr(1)) : std::string_view();
	return { value, end };
}

}

std::optional<std::string_view> raw_attribute(std::string_view attributes, std::string_view lower_name) {
	std::vector<std::pair<std::string_view, std::string_view>> spellings;
	for (std::size_t at = 0; at < attributes.size();) {
		if (!starts_name(attributes[at])) {
			++at;
			continue;
		}
		std::size_t end = at + 1;
		while (end < attributes.size() && continues_name(attributes[end])) ++end;
		const std::string_view name = attributes.substr(at, end - at);
		const auto [value, next] = read_value(attributes, end);
		at = next;
		if (portus::to_lower(name) != lower_name) continue;
		bool known = false;
		for (auto& [spelling, first] : spellings) {
			if (spelling != name) continue;
			known = true;
			if (first.empty()) first = value;
		}
		if (!known) spellings.emplace_back(name, value);
	}
	if (spellings.empty()) return std::nullopt;
	return spellings.back().second;
}

}
