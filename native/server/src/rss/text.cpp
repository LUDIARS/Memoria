// Domain: feed-ingestion
#include "rss/text.hpp"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

#include <portus/json.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"

namespace memoria::server::rss {

namespace {

constexpr double kLastCodePoint = 0x10FFFF;
constexpr std::string_view kReplacement = "\xEF\xBF\xBD";		//U+FFFD
constexpr std::size_t kSurrogateBytes = 3;

bool is_digit(char c, bool hex) {
	return (c >= '0' && c <= '9') || (hex && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')));
}

bool is_surrogate(char32_t code_point) {
	return code_point >= 0xD800 && code_point <= 0xDFFF;
}

//サロゲートの片割れも、そのままの番号の 3 バイトで書く (あとで join_surrogates が直す)
void append_code_unit(std::string& out, char32_t code_point) {
	if (!is_surrogate(code_point)) return js::append_utf8(out, code_point);
	out += static_cast<char>(0xE0 | (code_point >> 12));
	out += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
	out += static_cast<char>(0x80 | (code_point & 0x3F));
}

//2 つに分けて書かれた文字 (&#55357;&#56832;) を 1 つに戻す。相手のいない片割れは U+FFFD
std::string join_surrogates(std::string_view text) {
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		const js::DecodedChar found = js::char_at(text, at);
		at += found.bytes;
		if (!is_surrogate(found.code_point)) {
			out.append(text.substr(at - found.bytes, found.bytes));
			continue;
		}
		const char32_t next = found.code_point < 0xDC00 && at < text.size() ? js::char_at(text, at).code_point : 0;
		if (next >= 0xDC00 && next <= 0xDFFF) {
			js::append_utf8(out, 0x10000 + ((found.code_point - 0xD800) << 10) + (next - 0xDC00));
			at += kSurrogateBytes;
		} else {
			out += kReplacement;
		}
	}
	return out;
}

std::string decode_numeric(std::string_view text, bool hex) {
	const std::string_view prefix = hex ? "&#x" : "&#";
	std::string out;
	std::size_t at = 0;
	for (std::size_t found = text.find(prefix); found != std::string_view::npos; found = text.find(prefix, found)) {
		const std::size_t start = found + prefix.size();
		std::size_t end = start;
		while (end < text.size() && is_digit(text[end], hex)) ++end;
		if (end == start || end >= text.size() || text[end] != ';') {
			found = end;
			continue;
		}
		const std::string digits = (hex ? "0x" : "") + std::string(text.substr(start, end - start));
		const double code_point = portus::js_number(digits).value_or(0);
		if (code_point > kLastCodePoint) throw std::runtime_error("Invalid code point " + js::to_string(portus::Json(code_point)));
		out.append(text.substr(at, found - at));
		append_code_unit(out, static_cast<char32_t>(code_point));
		at = found = end + 1;
	}
	return out.append(text.substr(at));
}

bool is_quote(char c) {
	return c == '"' || c == '\'';
}

}

std::string replace_all(std::string_view text, std::string_view from, std::string_view to) {
	std::string out;
	std::size_t at = 0;
	for (std::size_t found = text.find(from); found != std::string_view::npos; found = text.find(from, at)) {
		out.append(text.substr(at, found - at)).append(to);
		at = found + from.size();
	}
	return out.append(text.substr(at));
}

std::string slice_units(std::string_view text, std::size_t units) {
	std::string out = js::slice_units(text, units);
	//units を使い切っていないのに続きがあれば、次の文字が半分だけ入る
	if (out.size() < text.size() && js::slice_units(text, units + 1).size() > out.size() && js::char_at(text, out.size()).bytes == 4) out += kReplacement;
	return out;
}

std::string decode_entities(std::string_view text) {
	constexpr std::array<std::pair<std::string_view, std::string_view>, 6> kNamed = {
		{ { "&amp;", "&" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&#39;", "'" }, { "&apos;", "'" } },
	};
	if (text.find('&') == std::string_view::npos) return std::string(text);
	std::string out = join_surrogates(decode_numeric(decode_numeric(text, true), false));
	for (const auto& [from, to] : kNamed) out = replace_all(out, from, to);
	return out;
}

std::string without_blocks(std::string_view html, std::string_view open, std::string_view close) {
	const std::string lower = portus::to_lower(html);
	std::string out;
	std::size_t at = 0;
	for (std::size_t start = lower.find(open); start != std::string::npos; start = lower.find(open, at)) {
		const std::size_t end = lower.find(close, start + open.size());
		if (end == std::string::npos) break;
		out.append(html.substr(at, start - at));
		at = end + close.size();
	}
	return out.append(html.substr(at));
}

std::string without_tags(std::string_view html) {
	std::string out;
	std::size_t at = 0;
	for (std::size_t start = html.find('<'); start != std::string_view::npos; start = html.find('<', start)) {
		const std::size_t end = html.find('>', start);
		if (end == std::string_view::npos) break;
		if (end == start + 1) {		//"<>" は札ではない
			start = end;
			continue;
		}
		out.append(html.substr(at, start - at)) += ' ';
		at = start = end + 1;
	}
	return out.append(html.substr(at));
}

std::string strip_html(std::string_view html) {
	const std::string text = without_tags(without_blocks(without_blocks(html, "<style", "</style>"), "<script", "</script>"));
	return js::collapse_whitespace(decode_entities(replace_all(text, "&nbsp;", " ")));
}

std::string clip(const std::string& text, std::size_t max) {
	const std::string head = slice_units(text, max);
	if (head == text) return text;
	//頭に印を置いて、後ろの空白だけを除く
	const std::string marked = "|" + head;
	return std::string(portus::ecma_trim(marked).substr(1)) + "…";
}

std::optional<std::string> first_image(std::string_view html) {
	constexpr std::string_view kImage = "<img";
	constexpr std::string_view kSource = "src=";
	const std::string lower = portus::to_lower(html);
	for (std::size_t tag = lower.find(kImage); tag != std::string::npos;) {
		const std::size_t tag_end = std::min(lower.find('>', tag), lower.size());
		//1 つの札に src がいくつもあれば、後ろのもの
		for (std::size_t source = lower.rfind(kSource, tag_end); source != std::string::npos && source > tag + kImage.size(); source = lower.rfind(kSource, source - 1)) {
			const std::size_t open = source + kSource.size();
			if (open >= tag_end || !is_quote(html[open])) continue;
			const std::size_t close = html.find_first_of("\"'", open + 1);
			if (close != std::string_view::npos && close > open + 1) return std::string(html.substr(open + 1, close - open - 1));
		}
		tag = lower.find(kImage, tag_end);
	}
	return std::nullopt;
}

}
