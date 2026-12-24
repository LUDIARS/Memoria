// Domain: hub-ai-article-sharing
#include "outbound_check/secret_strings.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace memoria::server::outbound_check {

namespace {

bool is_key_char(char32_t one) {
	return is_word(one) || one == U'-';
}

bool is_upper_or_digit(char32_t one) {
	return is_ascii_digit(one) || (one >= U'A' && one <= U'Z');
}

struct KeyShape {
	std::u32string_view prefix;
	bool (*is_body)(char32_t);
	std::size_t min_body;		//prefix の後に続く文字の、いちばん少ない数
};

constexpr KeyShape kKeyShapes[] = {
	{ U"github_pat_", is_word, 20 }, { U"ghp_", is_word, 20 }, { U"gho_", is_word, 20 }, { U"ghu_", is_word, 20 }, { U"ghs_", is_word, 20 }, { U"ghr_", is_word, 20 },
	{ U"sk-", is_key_char, 20 },
	{ U"AKIA", is_upper_or_digit, 16 },
	{ U"AIza", is_key_char, 30 },
};

bool has_shape(const ScanText& text, std::size_t start, const KeyShape& shape) {
	if (!text.has(start, shape.prefix)) return false;
	for (std::size_t i = 0; i < shape.min_body; ++i) {
		if (!shape.is_body(text.at(start + shape.prefix.size() + i))) return false;
	}
	return true;
}

//JWT (見出し.中身.署名)。長い並びを何度も数え直さないように、数えた終わりを覚えておく
class JwtShape {
public:
	bool matches(const ScanText& text, std::size_t start) {
		const std::optional<std::size_t> claims = part_end(text, start, kEncodedObject);
		if (!claims) return false;
		const std::optional<std::size_t> signature = part_end(text, *claims + 1, kEncodedObject);
		return signature && run_end(text, *signature + 1) >= *signature + 1 + kMinPart;
	}

private:
	static constexpr std::u32string_view kEncodedObject = U"eyJ";		//{" で始まる JSON を base64 にしたもの
	static constexpr std::size_t kMinPart = 10;

	//opening で始まる 1 つ分の後ろの、点の場所
	std::optional<std::size_t> part_end(const ScanText& text, std::size_t start, std::u32string_view opening) {
		if (!text.has(start, opening)) return std::nullopt;
		const std::size_t body = start + opening.size();
		const std::size_t end = run_end(text, body);
		return end >= body + kMinPart && text.at(end) == U'.' ? std::optional(end) : std::nullopt;
	}

	std::size_t run_end(const ScanText& text, std::size_t start) {
		for (const Run& run : runs_) {
			if (start >= run.start && start < run.end) return run.end;
		}
		std::size_t end = start;
		while (is_key_char(text.at(end))) ++end;
		runs_[next_run_++ % runs_.size()] = { start, end };
		return end;
	}

	struct Run {
		std::size_t start = 0;
		std::size_t end = 0;
	};
	std::array<Run, 3> runs_{};		//3 つの部分の分
	std::size_t next_run_ = 0;
};

bool is_mail_name(char32_t one) {
	return is_ascii_alnum(one) || std::u32string_view(U"._%+-").contains(one);
}

bool is_mail_host(char32_t one) {
	return is_ascii_alnum(one) || one == U'.' || one == U'-';
}

//start から「名前.英字 2 文字以上」が続くか
bool has_mail_host(const ScanText& text, std::size_t start) {
	if (!is_mail_host(text.at(start))) return false;
	for (std::size_t i = start + 1; is_mail_host(text.at(i)); ++i) {
		if (text.at(i) == U'.' && is_ascii_letter(text.at(i + 1)) && is_ascii_letter(text.at(i + 2))) return true;
	}
	return false;
}

}

std::optional<std::size_t> find_private_key(const ScanText& text) {
	return first_match(text, [](const ScanText& all, std::size_t at) {
		constexpr std::u32string_view kOpening = U"-----BEGIN ";
		if (!all.has(at, kOpening)) return false;
		std::size_t name = at + kOpening.size();
		if (all.has(name, U"PGP PRIVATE KEY BLOCK-----")) return true;
		for (const std::u32string_view kind : { U"RSA ", U"EC ", U"DSA ", U"OPENSSH ", U"ENCRYPTED " }) {
			if (!all.has(name, kind)) continue;
			name += kind.size();
			break;
		}
		return all.has(name, U"PRIVATE KEY-----");
	});
}

std::optional<std::size_t> find_access_token(const ScanText& text) {
	JwtShape jwt;
	return first_match(text, [&jwt](const ScanText& all, std::size_t at) {
		return std::ranges::any_of(kKeyShapes, [&](const KeyShape& shape) { return has_shape(all, at, shape); }) || jwt.matches(all, at);
	});
}

std::optional<std::size_t> find_email_address(const ScanText& text) {
	std::size_t name = 0;		//@ の前に続いている名前の頭
	for (std::size_t at = 0; at < text.size(); ++at) {
		if (is_mail_name(text.at(at))) continue;
		if (text.at(at) == U'@' && name < at && has_mail_host(text, at + 1)) return name;
		name = at + 1;
	}
	return std::nullopt;
}

}
