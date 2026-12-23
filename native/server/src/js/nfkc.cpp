#include "js/nfkc.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <utility>

#include "js/nfkc_table.hpp"
#include "js/utf8.hpp"

namespace memoria::server::js {

namespace {

void append_form(std::u32string& out, char32_t code_point) {
	const std::span runs(kNfkcRuns, kNfkcRunCount);
	const auto run = std::ranges::lower_bound(runs, code_point, {}, [](const NfkcRun& one) { return static_cast<char32_t>(one.last); });
	if (run != runs.end() && code_point >= run->first) {
		out += static_cast<char32_t>(static_cast<std::int64_t>(code_point) + run->delta);
		return;
	}
	const std::span texts(kNfkcTexts, kNfkcTextCount);
	const auto found = std::ranges::lower_bound(texts, code_point, {}, [](const NfkcText& one) { return static_cast<char32_t>(one.code_point); });
	if (found == texts.end() || found->code_point != code_point) {
		out += code_point;
		return;
	}
	const std::string_view text = found->text;
	for (std::size_t at = 0; at < text.size();) {
		const DecodedChar one = char_at(text, at);
		out += one.code_point;
		at += one.bytes;
	}
}

//ハングルの字母の組。1 つの音節になる
std::optional<char32_t> compose_syllable(char32_t first, char32_t second) {
	constexpr char32_t kSyllable = 0xAC00;
	constexpr char32_t kLead = 0x1100;
	constexpr char32_t kVowel = 0x1161;
	constexpr char32_t kTail = 0x11A7;
	constexpr char32_t kLeads = 19;
	constexpr char32_t kVowels = 21;
	constexpr char32_t kTails = 28;
	if (first >= kLead && first < kLead + kLeads && second >= kVowel && second < kVowel + kVowels) {
		return kSyllable + ((first - kLead) * kVowels + (second - kVowel)) * kTails;
	}
	const bool lacks_tail = first >= kSyllable && first < kSyllable + kLeads * kVowels * kTails && (first - kSyllable) % kTails == 0;
	if (lacks_tail && second > kTail && second < kTail + kTails) return first + (second - kTail);
	return std::nullopt;
}

std::optional<char32_t> compose(char32_t first, char32_t second) {
	const std::span pairs(kNfkcPairs, kNfkcPairCount);
	const auto key = std::pair<std::uint32_t, std::uint32_t>(first, second);
	const auto found = std::ranges::lower_bound(pairs, key, {}, [](const NfkcPair& one) { return std::pair(one.first, one.second); });
	if (found != pairs.end() && found->first == first && found->second == second) return found->composed;
	return compose_syllable(first, second);
}

}

std::string nfkc(std::string_view text) {
	std::u32string forms;
	for (std::size_t at = 0; at < text.size();) {
		const DecodedChar found = char_at(text, at);
		append_form(forms, found.code_point);
		at += found.bytes;
	}
	std::u32string composed;
	for (const char32_t code_point : forms) {
		const std::optional<char32_t> joined = composed.empty() ? std::nullopt : compose(composed.back(), code_point);
		if (joined) composed.back() = *joined;
		else composed += code_point;
	}
	std::string out;
	for (const char32_t code_point : composed) append_utf8(out, code_point);
	return out;
}

}
