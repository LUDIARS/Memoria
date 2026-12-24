// Domain: shopping-search
#include "shopping/offer_text.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include <lapilli/js_math.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/utf8.hpp"

namespace memoria::server::shopping {

namespace {

constexpr std::string_view kYen = "円";

bool is_digit(char c) {
	return c >= '0' && c <= '9';
}

bool starts_at(std::string_view text, std::size_t at, std::string_view word) {
	return text.substr(std::min(at, text.size())).starts_with(word);
}

std::size_t skip_spaces(std::string_view text, std::size_t at) {
	while (at < text.size()) {
		const std::size_t bytes = js::whitespace_at(text, at);
		if (bytes == 0) break;
		at += bytes;
	}
	return at;
}

//at にある語のどれかを読み飛ばした位置。どれも無ければ at
std::size_t skip_any(std::string_view text, std::size_t at, std::initializer_list<std::string_view> words) {
	for (const std::string_view word : words) {
		if (starts_at(text, at, word)) return at + word.size();
	}
	return at;
}

std::size_t amount_end(std::string_view text, std::size_t at) {
	while (at < text.size() && (is_digit(text[at]) || text[at] == ',')) ++at;
	return at;
}

double amount_of(std::string_view digits_and_commas) {
	std::string digits(digits_and_commas);
	std::erase(digits, ',');
	return portus::js_number(digits).value_or(0);
}

std::optional<double> find_price(std::string_view text) {
	for (std::size_t at = 0; at < text.size();) {
		if (const std::size_t sign_end = skip_any(text, at, { "￥", "¥" }); sign_end != at) {
			const std::size_t start = skip_spaces(text, sign_end);
			const std::size_t end = amount_end(text, start);
			if (end > start) return amount_of(text.substr(start, end - start));
			at = sign_end;
			continue;
		}
		const std::size_t end = amount_end(text, at);
		if (end > at && starts_at(text, skip_spaces(text, end), kYen)) return amount_of(text.substr(at, end - at));
		at = std::max(end, at + 1);
	}
	return std::nullopt;
}

//at から始まる「30 % OFF」の終わり。違えば at
std::size_t percent_off_end(std::string_view text, std::size_t at) {
	for (const std::size_t digits : { std::size_t{ 2 }, std::size_t{ 1 } }) {
		if (at + digits > text.size() || !std::ranges::all_of(text.substr(at, digits), is_digit)) continue;
		const std::size_t sign = skip_spaces(text, at + digits);
		if (!starts_at(text, sign, "%")) continue;
		const std::size_t word = skip_spaces(text, sign + 1);
		if (portus::to_lower(text.substr(word, 3)) == "off") return word + 3;
		if (starts_at(text, word, "オフ")) return word + std::string_view("オフ").size();
	}
	return at;
}

std::size_t sale_word_end(std::string_view text, std::size_t at) {
	constexpr std::string_view kSuperDeal = "スーパーDEAL";
	if (portus::to_lower(text.substr(at, kSuperDeal.size())) == portus::to_lower(kSuperDeal)) return at + kSuperDeal.size();
	return skip_any(text, at, { "タイムセール", "セール", "特売", "お買い得", "ポイントバック", "クーポン" });
}

bool excludes_free_shipping(std::string_view text) {
	for (std::size_t at = 0; at < text.size(); ++at) {
		const std::size_t end = skip_any(text, at, { "送料無料", "配送料無料", "無料配送" });
		if (end == at) continue;
		const std::size_t word = skip_spaces(text, end);
		if (skip_any(text, word, { "の対象外", "対象外", "ではない", "不可", "なし" }) != word) return true;
	}
	return false;
}

bool says_free_shipping(std::string_view text) {
	if (text.find("送料無料") != std::string_view::npos || text.find("無料配送") != std::string_view::npos) return true;
	constexpr std::string_view kShipping = "送料";
	for (std::size_t at = text.find(kShipping); at != std::string_view::npos; at = text.find(kShipping, at + 1)) {
		const std::size_t word = skip_spaces(text, at + kShipping.size());
		if (starts_at(text, word, "込") || (starts_at(text, word, "0") && starts_at(text, skip_spaces(text, word + 1), kYen))) return true;
	}
	return false;
}

//「送料: ¥500」「配送料 500 円」の数
std::optional<double> find_shipping_fee(std::string_view text) {
	for (std::size_t at = 0; at < text.size(); ++at) {
		for (const std::string_view name : { "送料", "配送料", "配送" }) {
			if (!starts_at(text, at, name)) continue;
			std::size_t next = skip_spaces(text, at + name.size());
			next = skip_spaces(text, skip_any(text, next, { "込み", "込", ":", "：", "は", "が", "+" }));
			next = skip_spaces(text, skip_any(text, next, { "￥", "¥" }));
			if (const std::size_t end = amount_end(text, next); end > next) return amount_of(text.substr(next, end - next));
		}
	}
	return std::nullopt;
}

}

bool has_price(std::string_view text) {
	return find_price(text).has_value();
}

std::optional<double> yen_in(std::string_view text) {
	std::string digits(text);
	std::erase(digits, ',');
	const std::optional<double> direct = portus::js_number(digits);
	const std::optional<double> amount = direct && std::isfinite(*direct) ? direct : find_price(text);
	if (!amount || !std::isfinite(*amount)) return std::nullopt;
	return lapilli::js_math::js_round(*amount);
}

std::optional<double> yen_of(const portus::Json& value) {
	if (value.is_string()) return yen_in(value.as_string());
	if (!value.is_number() || !std::isfinite(value.as_number())) return std::nullopt;
	return lapilli::js_math::js_round(value.as_number());
}

std::optional<std::string> find_sale_label(std::string_view text) {
	for (std::size_t at = 0; at < text.size(); ++at) {
		std::size_t end = percent_off_end(text, at);
		if (end == at) end = sale_word_end(text, at);
		if (end != at) return std::string(text.substr(at, end - at));
	}
	return std::nullopt;
}

Shipping shipping_of_source(const Source& source) {
	if (source.shipping_mode == "in_store") return { 0, "in_store" };
	if (source.shipping_mode == "free") return { 0, "source_free" };
	if (source.shipping_mode == "flat" && source.flat_shipping_yen) return { source.flat_shipping_yen, "flat" };
	return {};
}

Shipping shipping_in_text(std::string_view text, const Source& source) {
	if (says_free_shipping(text) && !excludes_free_shipping(text)) return { 0, "page_free" };
	if (const std::optional<double> fee = find_shipping_fee(text); fee && std::isfinite(*fee)) return { fee, "page_amount" };
	return shipping_of_source(source);
}

}
