// Domain: memo-and-diary
#include "bookmarks/fetch_page.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string_view>
#include <utility>

#include <portus/util.hpp>

#include "js/utf8.hpp"
#include "net/fetch_error.hpp"
#include "net/public_fetch.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::bookmarks {

namespace {

std::string replace_all(std::string_view text, std::string_view from, std::string_view to) {
	std::string out;
	std::size_t at = 0;
	for (std::size_t found = text.find(from); found != std::string_view::npos; found = text.find(from, at)) {
		out.append(text.substr(at, found - at)).append(to);
		at = found + from.size();
	}
	return out.append(text.substr(at));
}

int digit_value(char c, bool hex) {
	if (c >= '0' && c <= '9') return c - '0';
	if (hex && c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (hex && c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

struct CodeUnit {
	char32_t value = 0;
	std::size_t length = 0;		//読んだバイト数。0 なら数値の参照ではない
};

//"&#123;" か "&#x7b;"。Node 版の String.fromCharCode と同じく、下の 16 ビットだけが残る
CodeUnit numeric_reference(std::string_view rest, bool hex) {
	const std::string_view prefix = hex ? "&#x" : "&#";
	if (!portus::starts_with(rest, prefix)) return {};
	std::size_t at = prefix.size();
	std::uint32_t value = 0;
	for (; at < rest.size() && digit_value(rest[at], hex) >= 0; ++at) {
		value = (value * (hex ? 16U : 10U) + static_cast<std::uint32_t>(digit_value(rest[at], hex))) & 0xFFFFU;
	}
	if (at == prefix.size() || at >= rest.size() || rest[at] != ';') return {};
	return { value, at + 1 };
}

std::string decode_numeric(std::string_view text, bool hex) {
	std::string out;
	for (std::size_t at = 0; at < text.size();) {
		const CodeUnit unit = numeric_reference(text.substr(at), hex);
		if (unit.length == 0) {
			out += text[at++];
			continue;
		}
		at += unit.length;
		//&#55357;&#56832; のように 2 つに分けて書かれた文字は、1 つに戻す
		const CodeUnit low = unit.value >= 0xD800 && unit.value <= 0xDBFF ? numeric_reference(text.substr(at), hex) : CodeUnit{};
		if (low.length > 0 && low.value >= 0xDC00 && low.value <= 0xDFFF) {
			js::append_utf8(out, 0x10000 + ((unit.value - 0xD800) << 10) + (low.value - 0xDC00));
			at += low.length;
		} else {
			js::append_utf8(out, unit.value);
		}
	}
	return out;
}

//よく使うものだけを、この順に戻す (&amp;lt; は < まで戻る)
std::string decode_common_entities(std::string_view text) {
	constexpr std::array<std::pair<std::string_view, std::string_view>, 5> kNamed = {
		{ { "&amp;", "&" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&#39;", "'" } },
	};
	std::string out(text);
	for (const auto& [from, to] : kNamed) out = replace_all(out, from, to);
	return decode_numeric(decode_numeric(out, false), true);
}

}

std::string page_title(std::string_view html) {
	const std::string lower = portus::to_lower(html);
	const std::size_t tag = lower.find("<title");
	if (tag == std::string::npos) return "";
	const std::size_t open_end = lower.find('>', tag);
	if (open_end == std::string::npos) return "";
	const std::size_t close = lower.find("</title>", open_end + 1);
	if (close == std::string::npos) return "";
	return js::collapse_whitespace(decode_common_entities(html.substr(open_end + 1, close - open_end - 1)));
}

FetchedPage fetch_page(const std::string& url, const net::CancelFlag& cancel, const net::PublicNetwork& network, std::chrono::milliseconds timeout) {
	net::PublicFetchOptions options;
	options.timeout = timeout;
	options.cancel = cancel;
	net::PublicText page = [&] {
		try {
			return net::fetch_public_text(url, options, network);
		} catch (const std::exception&) {
			if (runtime::is_stopped(cancel)) throw runtime::Stopped{};
			throw;
		}
	}();
	const std::string type = portus::to_lower(page.content_type);
	if (type.find("text/html") == std::string::npos && type.find("application/xhtml") == std::string::npos) {
		throw net::UnsupportedContent("unsupported content-type: " + page.content_type);
	}
	std::string title = page_title(page.text);
	return { std::move(page.text), std::move(title) };
}

}
