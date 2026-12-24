// Domain: llm-observatory
#include "llm_usage/price.hpp"

#include <algorithm>
#include <array>

#include <portus/text.hpp>

#include "js/lower_case.hpp"

namespace memoria::server::llm_usage {

namespace {

constexpr double kTokensPerUnit = 1'000'000;

//100 万トークンあたりのドル
struct ClaudeRate {
	std::string_view id;
	double input;
	double write_5m;
	double write_1h;
	double cache_read;
	double output;
};

//https://platform.claude.com/docs/en/about-claude/pricing (2026-09-29 に確かめたもの)
constexpr std::array kClaudeRates{
	ClaudeRate{ "claude-fable-5-1", 10, 12.5, 20, 0.25, 50 },
	ClaudeRate{ "claude-mythos-5-1", 10, 12.5, 20, 0.25, 50 },
	ClaudeRate{ "claude-fable-5", 10, 12.5, 20, 1, 50 },
	ClaudeRate{ "claude-mythos-5", 10, 12.5, 20, 1, 50 },
	ClaudeRate{ "claude-opus-5-5", 4, 5, 8, 0.2, 20 },
	ClaudeRate{ "claude-opus-5", 5, 6.25, 10, 0.5, 25 },
	ClaudeRate{ "claude-opus-4-8", 5, 6.25, 10, 0.5, 25 },
	ClaudeRate{ "claude-opus-4-7", 5, 6.25, 10, 0.5, 25 },
	ClaudeRate{ "claude-opus-4-6", 5, 6.25, 10, 0.5, 25 },
	ClaudeRate{ "claude-opus-4-5", 5, 6.25, 10, 0.5, 25 },
	ClaudeRate{ "claude-opus-4-1", 15, 18.75, 30, 1.5, 75 },
	ClaudeRate{ "claude-opus-4", 15, 18.75, 30, 1.5, 75 },
	ClaudeRate{ "claude-sonnet-5-5", 2, 2.5, 4, 0.2, 10 },
	ClaudeRate{ "claude-sonnet-5", 2, 2.5, 4, 0.2, 10 },
	ClaudeRate{ "claude-sonnet-4-6", 3, 3.75, 6, 0.3, 15 },
	ClaudeRate{ "claude-sonnet-4-5", 3, 3.75, 6, 0.3, 15 },
	ClaudeRate{ "claude-sonnet-4", 3, 3.75, 6, 0.3, 15 },
	ClaudeRate{ "claude-haiku-4-5", 1, 1.25, 2, 0.1, 5 },
	ClaudeRate{ "claude-haiku-3-5", 0.8, 1, 1.6, 0.08, 4 },
};

struct CodexRate {
	std::string_view id;
	double input;
	double cache_read;
	double output;
};

//https://developers.openai.com/api/docs/pricing (2026-09-29 に確かめたもの)。載っていないモデルは値段なしのままにする
constexpr std::array kOpenAiRates{
	CodexRate{ "gpt-6-astra", 10, 1, 50 },
	CodexRate{ "gpt-6-sol", 2, 0.2, 10 },
	CodexRate{ "gpt-6-luna", 0.1, 0.01, 0.5 },
	CodexRate{ "gpt-5.6-sol", 4, 0.4, 20 },
	CodexRate{ "gpt-5.6-terra", 2, 0.2, 12 },
	CodexRate{ "gpt-5.6-luna", 0.2, 0.02, 1.2 },
	CodexRate{ "gpt-5.5", 5, 0.5, 30 },
	CodexRate{ "gpt-5.4", 2.5, 0.25, 15 },
	CodexRate{ "gpt-5.3-codex", 1.75, 0.175, 14 },
	CodexRate{ "gpt-5.2", 1.75, 0.175, 14 },
	CodexRate{ "gpt-5.1", 1.25, 0.125, 10 },
	CodexRate{ "gpt-5", 1.25, 0.125, 10 },
};

//https://learn.chatgpt.com/docs/pricing (2026-09-29 に確かめたもの)。100 万トークンあたりのクレジット
constexpr std::array kCodexCreditRates{
	CodexRate{ "gpt-6-astra", 250, 25, 1250 },
	CodexRate{ "gpt-6-sol", 50, 5, 250 },
	CodexRate{ "gpt-6-luna", 2.5, 0.25, 12.5 },
	CodexRate{ "gpt-5.6-sol", 100, 10, 500 },
	CodexRate{ "gpt-5.6-luna", 5, 0.5, 30 },
};

template <class Rates>
auto find_rate(const Rates& rates, std::string_view id) {
	const auto found = std::ranges::find(rates, id, [](const auto& rate) { return rate.id; });
	return found == rates.end() ? nullptr : &*found;
}

bool is_digit(char c) {
	return c >= '0' && c <= '9';
}

//終わりが form (d は数字) なら外す
void drop_suffix(std::string& id, std::string_view form) {
	if (id.size() < form.size()) return;
	const std::string_view tail = std::string_view(id).substr(id.size() - form.size());
	if (std::ranges::equal(tail, form, [](char c, char expected) { return expected == 'd' ? is_digit(c) : c == expected; })) id.resize(id.size() - form.size());
}

//"[1m]" のような、終わりの [ ] の組
void drop_bracket_tag(std::string& id) {
	if (!id.ends_with(']')) return;
	const std::string_view before = std::string_view(id).substr(0, id.size() - 1);
	const std::size_t previous = before.rfind(']');
	const std::size_t open = before.find('[', previous == std::string_view::npos ? 0 : previous + 1);
	if (open != std::string_view::npos) id.resize(open);
}

//Bedrock の "us.anthropic."
void drop_bedrock_prefix(std::string& id) {
	constexpr std::string_view kVendor = "anthropic.";
	constexpr std::size_t kMinRegion = 2;
	constexpr std::size_t kMaxRegion = 4;
	const std::size_t region = static_cast<std::size_t>(std::ranges::find_if_not(id, [](char c) { return c >= 'a' && c <= 'z'; }) - id.begin());
	const bool has_region = region >= kMinRegion && region <= kMaxRegion && region < id.size() && id[region] == '.';
	const std::size_t start = has_region ? region + 1 : 0;
	if (std::string_view(id).substr(start).starts_with(kVendor)) id.erase(0, start + kVendor.size());
}

//Bedrock の "-v1:0"
void drop_revision(std::string& id) {
	const auto digits_before = [&](std::size_t end) {
		std::size_t start = end;
		while (start > 0 && is_digit(id[start - 1])) --start;
		return start;
	};
	const auto ends_at_version = [&](std::size_t end) -> std::size_t {
		const std::size_t start = digits_before(end);
		return start < end && start >= 2 && id[start - 1] == 'v' && id[start - 2] == '-' ? start - 2 : std::string::npos;
	};
	std::size_t cut = ends_at_version(id.size());
	if (cut == std::string::npos) {
		const std::size_t minor = digits_before(id.size());
		if (minor < id.size() && minor > 0 && id[minor - 1] == ':') cut = ends_at_version(minor - 1);
	}
	if (cut != std::string::npos) id.resize(cut);
}

double per_unit(double tokens, double rate) {
	return tokens * rate / kTokensPerUnit;
}

Cost priced(std::string basis, const CostParts& parts) {
	return { .usd = parts.input + parts.cache_read + parts.cache_write + parts.output, .parts = parts, .basis = std::move(basis), .codex_credits = std::nullopt };
}

Cost unpriced() {
	return { .usd = std::nullopt, .parts = std::nullopt, .basis = "unpriced", .codex_credits = std::nullopt };
}

//期限の分からない書き込みは、安いほう (5 分) の値段で数える
Cost claude_cost(const std::string& id, const Tokens& tokens) {
	const ClaudeRate* const rate = find_rate(kClaudeRates, id);
	if (!rate) return unpriced();
	return priced("anthropic:" + id, {
		.input = per_unit(tokens.input, rate->input), .cache_read = per_unit(tokens.cache_read, rate->cache_read),
		.cache_write = per_unit(tokens.cache_write_5m + tokens.cache_write_unknown, rate->write_5m) + per_unit(tokens.cache_write_1h, rate->write_1h),
		.output = per_unit(tokens.output, rate->output),
	});
}

Cost codex_cost(const std::string& id, const Tokens& tokens) {
	const CodexRate* const rate = find_rate(kOpenAiRates, id);
	Cost cost = rate ? priced("openai:" + id, {
		.input = per_unit(tokens.input, rate->input), .cache_read = per_unit(tokens.cache_read, rate->cache_read),
		.cache_write = per_unit(tokens.cache_write_5m + tokens.cache_write_unknown, rate->input) + per_unit(tokens.cache_write_1h, rate->input),
		.output = per_unit(tokens.output, rate->output),
	}) : unpriced();
	if (const CodexRate* const credits = find_rate(kCodexCreditRates, id)) {
		cost.codex_credits = (tokens.input * credits->input + tokens.cache_read * credits->cache_read + tokens.output * credits->output) / kTokensPerUnit;
	}
	return cost;
}

}

std::string plain_model_id(std::string_view provider, std::string_view written) {
	std::string id = js::to_lower_case(portus::ecma_trim(written));
	if (provider == kClaudeCode) {
		drop_bracket_tag(id);
		drop_bedrock_prefix(id);
		drop_revision(id);
		drop_suffix(id, "-dddddddd");
		return id;
	}
	constexpr std::string_view kVendor = "openai/";
	if (id.starts_with(kVendor)) id.erase(0, kVendor.size());
	drop_suffix(id, "-dddd-dd-dd");
	return !id.empty() && is_digit(id.front()) ? "gpt-" + id : id;		//Codex は "5.3-codex" とだけ書いていたことがある
}

Cost estimate_cost(std::string_view provider, std::string_view model, const Tokens& tokens) {
	const std::string id = plain_model_id(provider, model);
	return provider == kClaudeCode ? claude_cost(id, tokens) : codex_cost(id, tokens);
}

}
