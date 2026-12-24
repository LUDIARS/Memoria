// Domain: llm-observatory
#pragma once
//公式の値段の表と、そこから出す見積もり (server/llm-usage/price-table.ts・codex-credits.ts・cost-estimator.ts)。請求書ではない
#include <optional>
#include <string>
#include <string_view>

#include "llm_usage/usage.hpp"

namespace memoria::server::llm_usage {

//下の表の値を変えたら必ず変える。違う版で出した行は、次の読み取りのときに計算し直される
inline constexpr const char* kPriceVersion = "2026-09-29";

struct CostParts {
	double input = 0;
	double cache_read = 0;
	double cache_write = 0;
	double output = 0;
};

struct Cost {
	std::optional<double> usd;			//公式の値段が無いモデルは nullopt (0 ドルとは数えない)
	std::optional<CostParts> parts;
	std::string basis;
	std::optional<double> codex_credits;		//ChatGPT のプランのクレジット。表に無ければ nullopt
};

[[nodiscard]] Cost estimate_cost(std::string_view provider, std::string_view model, const Tokens& tokens);

//日付・地域・文脈の長さの印を外した名前。別名 (opus など) は、値段を当て推量しないためにそのまま残す
[[nodiscard]] std::string plain_model_id(std::string_view provider, std::string_view written);

}
