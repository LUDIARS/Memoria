// Domain: hub-ai-article-sharing
#include "outbound_check/environment_mentions.hpp"

#include <algorithm>
#include <initializer_list>
#include <string_view>

#include <portus/text.hpp>

namespace memoria::server::outbound_check {

namespace {

//正規表現の m の付いた ^
bool is_line_start(const ScanText& text, std::size_t at) {
	return at == 0 || std::u32string_view(U"\n\r\u2028\u2029").contains(text.at(at - 1));
}

//word が続き、そこで語が終わるか
bool has_whole_end(const ScanText& text, std::size_t at, std::u32string_view word) {
	return text.has_ignoring_case(at, word) && !is_word_ignoring_case(text.at(at + word.size()));
}

bool is_env_file(const ScanText& text, std::size_t at) {
	constexpr std::u32string_view kFile = U".env";		//.env.local などは、ここまでで当たる
	if (is_line_start(text, at) && has_whole_end(text, at, kFile)) return true;
	return (text.at(at) == U'/' || portus::is_ecma_whitespace(text.at(at))) && has_whole_end(text, at + 1, kFile);
}

bool is_call(const ScanText& text, std::size_t at, std::u32string_view name) {
	if (!text.has_ignoring_case(at, name)) return false;
	std::size_t end = at + name.size();
	while (portus::is_ecma_whitespace(text.at(end))) ++end;
	return text.at(end) == U'(';
}

//変数の名前の頭になる文字か
bool starts_name(char32_t one) {
	return is_word_ignoring_case(one) && !is_ascii_digit(one);
}

//%NAME%
bool is_percent_name(const ScanText& text, std::size_t at) {
	if (text.at(at) != U'%' || !starts_name(text.at(at + 1))) return false;
	std::size_t end = at + 2;
	while (is_word_ignoring_case(text.at(end))) ++end;
	return text.at(end) == U'%';
}

bool is_environment_access(const ScanText& text, std::size_t at) {
	constexpr std::u32string_view kPowerShell = U"$env:";
	for (const std::u32string_view phrase : { U"環境変数", U"environment variable", U"os.environ" }) {
		if (text.has_ignoring_case(at, phrase)) return true;
	}
	if (is_env_file(text, at) || has_whole_end(text, at, U"process.env") || has_whole_end(text, at, U"import.meta.env")) return true;
	return is_call(text, at, U"getenv") || (text.has_ignoring_case(at, kPowerShell) && starts_name(text.at(at + kPowerShell.size()))) || is_percent_name(text, at);
}

//名前の後ろに、名前の続きが無いか
bool is_known_name(const ScanText& text, std::size_t at) {
	for (const std::u32string_view name : { U"HOME", U"USERPROFILE", U"APPDATA", U"LOCALAPPDATA", U"USERNAME", U"COMPUTERNAME", U"CODEX_HOME", U"ANATOMIA_HOME", U"CLAUDE_CONFIG_DIR" }) {
		if (text.has(at, name) && !is_word(text.at(at + name.size()))) return true;
	}
	return false;
}

}

std::optional<std::size_t> find_environment_access(const ScanText& text) {
	return first_match(text, is_environment_access);
}

std::optional<std::size_t> find_environment_name(const ScanText& text) {
	//名前の 1 つ前の文字から当たったことにする (行の頭なら名前から)
	return first_match(text, [](const ScanText& all, std::size_t at) {
		return (is_line_start(all, at) && is_known_name(all, at)) || (!is_word(all.at(at)) && is_known_name(all, at + 1));
	});
}

std::optional<std::size_t> find_personal_environment(const ScanText& text) {
	return first_match(text, [](const ScanText& all, std::size_t at) {
		return std::ranges::any_of(std::initializer_list<std::u32string_view>{ U"個人環境", U"ローカル環境", U"自分のpc", U"個人pc", U"手元のpc", U"開発機", U"マシン固有" },
			[&](std::u32string_view phrase) { return all.has_ignoring_case(at, phrase); });
	});
}

}
