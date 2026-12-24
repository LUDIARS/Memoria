// Domain: llm-observatory
#pragma once
//日本時間の日付 (server/llm-usage/usage-period.ts・sync-window.ts)
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "config.hpp"

namespace memoria::server::llm_usage {

[[nodiscard]] std::string jst_date(std::int64_t epoch_ms);
//date は "2026-01-02" の形の、暦にある日
[[nodiscard]] std::string shift_date(const std::string& date, int days);

//両端の日を含む
struct Period {
	std::string from;
	std::string to;
};

class InvalidPeriod : public std::runtime_error {
public:
	using std::runtime_error::runtime_error;
};

//書いていなければ、今日までの 7 日。形が違うか、前後が逆なら InvalidPeriod
[[nodiscard]] Period parse_period(const std::optional<std::string>& from, const std::optional<std::string>& to, std::int64_t now_ms);

//1 回の読み取りで見る日数 (MEMORIA_LLM_IMPORT_DAYS。1〜90)
[[nodiscard]] int import_days(const EnvLookup& env);
//今日を入れて days 日前の、日本時間の 0 時
[[nodiscard]] std::int64_t import_window_start(int days, std::int64_t now_ms);

}
