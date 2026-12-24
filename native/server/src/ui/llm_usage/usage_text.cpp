// Domain: web-frontend
#include "ui/llm_usage/usage_text.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "js/date_parse.hpp"
#include "ui/format.hpp"

namespace memoria::server::ui::llm_screen {

using portus::Json;

namespace {

//日本時間の年・月・日・時・分
struct JstTime {
	std::chrono::year_month_day day;
	std::chrono::hh_mm_ss<std::chrono::seconds> clock;
};

JstTime jst_time(std::int64_t epoch_seconds) {
	constexpr std::chrono::hours kAhead{ 9 };
	const std::chrono::sys_seconds at = std::chrono::sys_seconds(std::chrono::seconds(epoch_seconds)) + kAhead;
	const std::chrono::sys_days day = std::chrono::floor<std::chrono::days>(at);
	return { day, std::chrono::hh_mm_ss(at - day) };
}

}

std::string compact(double value) {
	constexpr double kStep = 10'000;
	constexpr std::array kUnits = { "", "万", "億", "兆" };
	double rounded = std::round(value);
	double scaled = value;
	std::size_t unit = 0;
	//丸めて 1 万になったら、次の単位にする
	while (std::abs(rounded) >= kStep && unit + 1 < kUnits.size()) {
		scaled /= kStep;
		rounded = std::round(scaled * 10) / 10;
		unit += 1;
	}
	return (unit == 0 ? grouped(rounded) : plain(Json(rounded))) + kUnits[unit];
}

std::string usd(double value) {
	constexpr double kLarge = 10;
	return "$" + fixed(value, value < kLarge ? 3 : 2);
}

std::string percent(const Json& rate) {
	return rate.is_number() ? fixed(rate.as_number() * 100, 1) + "%" : std::string(kNothing);
}

std::string jst_input(std::int64_t epoch_seconds) {
	const JstTime at = jst_time(epoch_seconds);
	std::array<char, 64> text{};
	std::snprintf(text.data(), text.size(), "%04d-%02u-%02uT%02d:%02d", static_cast<int>(at.day.year()), static_cast<unsigned>(at.day.month()), static_cast<unsigned>(at.day.day()),
		static_cast<int>(at.clock.hours().count()), static_cast<int>(at.clock.minutes().count()));
	return text.data();
}

std::string jst_day(std::int64_t epoch_seconds) {
	const JstTime at = jst_time(epoch_seconds);
	return std::to_string(static_cast<unsigned>(at.day.month())) + "/" + std::to_string(static_cast<unsigned>(at.day.day()));
}

std::string jst_clock(std::int64_t epoch_seconds) {
	constexpr std::size_t kClockAt = 11;		//"2026-01-02T"
	return jst_input(epoch_seconds).substr(kClockAt);
}

std::optional<std::int64_t> read_jst_input(std::string_view text) {
	constexpr std::int64_t kMsPerSecond = 1000;
	const std::optional<std::int64_t> at = js::parse_date(std::string(text) + ":00+09:00");
	if (!at) return std::nullopt;
	const std::int64_t seconds = *at / kMsPerSecond;
	return jst_input(seconds) == text ? std::optional(seconds) : std::nullopt;		//2 月 30 日など、読み替えられたものは受けない
}

Html number_card(std::string_view label, const std::string& value, std::string_view note) {
	return html(R"(<div class="number-card"><span>{}</span><b>{}</b>{}</div>)", label, value, note.empty() ? Html() : html(R"(<small>{}</small>)", note));
}

std::string unpriced_note(const Json& row) {
	const double responses = row.at("unpriced_responses").as_number();
	if (!(responses > 0)) return "定価での換算";
	return "料金の分からない応答 " + grouped(responses) + " 件 (" + compact(row.at("unpriced_tokens").as_number()) + ") を除く";
}

}
