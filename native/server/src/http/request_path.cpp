// Domain: http-api
#include "http/request_path.hpp"

#include <cstddef>

#include <portus/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::http {

namespace {

constexpr std::size_t kEscapeLength = 3;

//decodeURI が戻さない文字 (URL の区切りに使うもの) と、% 自身 (Hono は %25 を二重に逃がしてから戻す)
constexpr std::string_view kKeepEscaped = ";/?:@&=+$,#%";

//escape は "%xx" 1 つ。1 バイトの ASCII で、戻してはいけない文字か
bool is_reserved_escape(std::string_view escape) {
	std::string decoded;
	return portus::percent_decode_strict(escape, decoded) && decoded.size() == 1 && kKeepEscaped.find(decoded[0]) != std::string_view::npos;
}

//%xx が続く 1 かたまりを戻す。途中に戻せない列があれば、かたまりごと元のまま
std::string decode_run(std::string_view run) {
	std::string out;
	std::size_t start = 0;
	const auto flush = [&](std::size_t end) {
		std::string decoded;
		if (!portus::percent_decode_strict(run.substr(start, end - start), decoded)) return false;
		out += decoded;
		return true;
	};
	for (std::size_t i = 0; i < run.size(); i += kEscapeLength) {
		const std::string_view escape = run.substr(i, kEscapeLength);
		if (!is_reserved_escape(escape)) continue;
		if (!flush(i)) return std::string(run);
		out += escape;
		start = i + kEscapeLength;
	}
	return flush(run.size()) ? out : std::string(run);
}

bool is_hex(char c) {
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool is_escape_at(std::string_view text, std::size_t at) {
	return at + kEscapeLength <= text.size() && text[at] == '%' && is_hex(text[at + 1]) && is_hex(text[at + 2]);
}

}

std::string display_path(std::string_view received) {
	const std::string raw_path = portus::utf8_decode_lossy(received);		//バイトのまま届くこともある。記録は JSON で返すので、文字にしておく
	std::string out;
	std::size_t i = 0;
	while (i < raw_path.size()) {
		if (!is_escape_at(raw_path, i)) {
			out += raw_path[i++];
			continue;
		}
		std::size_t end = i;
		while (is_escape_at(raw_path, end)) end += kEscapeLength;
		out += decode_run(std::string_view(raw_path).substr(i, end - i));
		i = end;
	}
	return out;
}

}
