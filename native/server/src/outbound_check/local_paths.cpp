// Domain: hub-ai-article-sharing
#include "outbound_check/local_paths.hpp"

#include <algorithm>
#include <initializer_list>
#include <string_view>

#include <portus/text.hpp>

namespace memoria::server::outbound_check {

namespace {

bool is_separator(char32_t one) {
	return one == U'/' || one == U'\\';
}

//文の終わりでも空白でも / でもない
bool is_name_char(char32_t one) {
	return one != ScanText::kNone && one != U'/' && !portus::is_ecma_whitespace(one);
}

//start から 1 つ以上続く区切りの次。無ければ nullopt
std::optional<std::size_t> after_separators(const ScanText& text, std::size_t start) {
	std::size_t end = start;
	while (is_separator(text.at(end))) ++end;
	return end > start ? std::optional(end) : std::nullopt;
}

bool has_drive(const ScanText& text, std::size_t at) {
	return is_ascii_letter(text.at(at)) && text.at(at + 1) == U':';
}

//区切り・name・区切りの次
std::optional<std::size_t> after_directory(const ScanText& text, std::size_t start, std::u32string_view name) {
	const std::optional<std::size_t> at = after_separators(text, start);
	return at && text.has_ignoring_ascii_case(*at, name) ? after_separators(text, *at + name.size()) : std::nullopt;
}

bool is_user_path(const ScanText& text, std::size_t at) {
	if (has_drive(text, at)) {
		const std::optional<std::size_t> user = after_directory(text, at + 2, U"users");
		return user && is_name_char(text.at(*user));
	}
	if (text.at(at) != U'/') return false;
	constexpr std::u32string_view kMounted = U"/mnt/";		//WSL から見た Windows のドライブ
	constexpr std::u32string_view kUsers = U"/users/";
	const auto has_user = [&](std::size_t start, std::u32string_view root) {
		return text.has_ignoring_ascii_case(start, root) && is_name_char(text.at(start + root.size()));
	};
	const std::size_t drive = at + kMounted.size();
	if (text.has_ignoring_ascii_case(at, kMounted) && is_ascii_letter(text.at(drive)) && has_user(drive + 1, kUsers)) return true;
	return has_user(at, U"/home/") || has_user(at, kUsers);
}

bool is_workspace_path(const ScanText& text, std::size_t at) {
	constexpr std::u32string_view kWorkspace = U"ars";
	if (!has_drive(text, at)) return false;
	const std::optional<std::size_t> name = after_directory(text, at + 2, U"document");
	return name && text.has_ignoring_ascii_case(*name, kWorkspace) && !is_word(text.at(*name + kWorkspace.size()));
}

bool is_absolute_path(const ScanText& text, std::size_t at) {
	if (at > 0 && is_ascii_alnum(text.at(at - 1))) return false;
	if (has_drive(text, at)) return is_separator(text.at(at + 2));
	if (text.at(at) != U'/') return false;
	for (const std::u32string_view root : { U"/applications/", U"/library/", U"/users/", U"/bin/", U"/etc/", U"/home/", U"/lib/", U"/mnt/", U"/opt/", U"/private/", U"/root/", U"/sbin/",
			U"/srv/", U"/tmp/", U"/usr/", U"/var/", U"/volumes/" }) {
		if (text.has_ignoring_ascii_case(at, root)) return true;
	}
	return false;
}

//番地の続きになる文字。前後にあれば、別の名前の一部とみなす
bool is_host_char(char32_t one) {
	return is_ascii_alnum(one) || one == U'.' || one == U'-';
}

//点と 0〜255 の数の次。数でなければ nullopt
std::optional<std::size_t> after_octet(const ScanText& text, std::size_t start) {
	constexpr std::size_t kMaxDigits = 3;
	if (text.at(start) != U'.') return std::nullopt;
	std::size_t end = start + 1;
	unsigned value = 0;
	while (end <= start + kMaxDigits && is_ascii_digit(text.at(end))) value = value * 10 + static_cast<unsigned>(text.at(end++) - U'0');
	const std::size_t digits = end - start - 1;
	if (digits == 0 || (digits == kMaxDigits && (text.at(start + 1) == U'0' || value > 255))) return std::nullopt;
	return end;
}

//番地の次。番地でなければ nullopt
std::optional<std::size_t> after_local_host(const ScanText& text, std::size_t at) {
	constexpr std::u32string_view kName = U"localhost";
	constexpr std::u32string_view kLoopback = U"127";
	constexpr std::u32string_view kLoopback6 = U"::1";
	if (text.has_ignoring_ascii_case(at, kName)) return at + kName.size();
	if (text.has(at, kLoopback)) {
		std::optional<std::size_t> end = at + kLoopback.size();
		for (int octet = 0; octet < 3 && end; ++octet) end = after_octet(text, *end);
		return end;
	}
	const std::size_t address = at + (text.at(at) == U'[' ? 1 : 0);
	return text.has(address, kLoopback6) ? std::optional(address + kLoopback6.size()) : std::nullopt;
}

//ポートや ] は、続いても続かなくても当たる
bool is_local_endpoint(const ScanText& text, std::size_t at) {
	if (at > 0 && is_host_char(text.at(at - 1))) return false;
	const std::optional<std::size_t> end = after_local_host(text, at);
	return end && !is_host_char(text.at(*end));
}

}

std::optional<std::size_t> find_user_path(const ScanText& text) {
	return first_match(text, is_user_path);
}

std::optional<std::size_t> find_workspace_path(const ScanText& text) {
	return first_match(text, is_workspace_path);
}

std::optional<std::size_t> find_absolute_path(const ScanText& text) {
	return first_match(text, is_absolute_path);
}

std::optional<std::size_t> find_local_endpoint(const ScanText& text) {
	return first_match(text, is_local_endpoint);
}

}
