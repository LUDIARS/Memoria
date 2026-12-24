// Domain: llm-observatory
#include "llm_usage/jst_calendar.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

#include <portus/text.hpp>

#include "http/request.hpp"
#include "js/ascii_integer.hpp"
#include "js/date_parse.hpp"

namespace memoria::server::llm_usage {

namespace {

constexpr std::int64_t kJstOffsetMs = 9 * 60 * 60 * 1000;
constexpr std::int64_t kMsPerDay = 86'400'000;
constexpr std::size_t kDateLength = 10;
constexpr int kDefaultPeriodDays = 7;
constexpr int kDefaultImportDays = 8;
constexpr double kMaxImportDays = 90;
constexpr const char* kFirstYear = "1000";		//これより前の年は、Node 版では桁が足りずに断られる

std::int64_t jst_midnight(const std::string& date) {
	return js::parse_date(date + "T00:00:00+09:00").value();
}

bool is_calendar_date(const std::string& text) {
	if (!http::looks_like_date(text) || text < kFirstYear) return false;
	namespace chrono = std::chrono;
	const std::string_view date = text;
	const auto year = js::parse_ascii_integer<int>(date.substr(0, 4));
	const auto month = js::parse_ascii_integer<unsigned>(date.substr(5, 2));
	const auto day = js::parse_ascii_integer<unsigned>(date.substr(8, 2));
	return year && month && day && chrono::year_month_day(chrono::year(*year), chrono::month(*month), chrono::day(*day)).ok();
}

std::string valid_date(const std::string& text, const char* name) {
	if (!is_calendar_date(text)) throw InvalidPeriod(std::string(name) + " must be a YYYY-MM-DD date");
	return text;
}

}

std::string jst_date(std::int64_t epoch_ms) {
	return js::iso_string(static_cast<double>(epoch_ms + kJstOffsetMs)).substr(0, kDateLength);
}

std::string shift_date(const std::string& date, int days) {
	return jst_date(jst_midnight(date) + days * kMsPerDay);
}

Period parse_period(const std::optional<std::string>& from, const std::optional<std::string>& to, std::int64_t now_ms) {
	Period period;
	period.to = to ? valid_date(*to, "to") : jst_date(now_ms);
	period.from = from ? valid_date(*from, "from") : shift_date(period.to, 1 - kDefaultPeriodDays);
	if (period.from > period.to) throw InvalidPeriod("from must not be after to");
	return period;
}

int import_days(const EnvLookup& env) {
	const std::optional<std::string> written = env("MEMORIA_LLM_IMPORT_DAYS");
	const std::optional<double> days = written ? portus::js_number(*written) : std::optional<double>(kDefaultImportDays);
	if (!days || !std::isfinite(*days)) return kDefaultImportDays;
	return static_cast<int>(std::clamp(std::floor(*days), 1.0, kMaxImportDays));
}

std::int64_t import_window_start(int days, std::int64_t now_ms) {
	return jst_midnight(jst_date(now_ms)) - (days - 1) * kMsPerDay;
}

}
