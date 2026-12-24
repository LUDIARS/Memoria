// Domain: environment-sensing
#include "photo_meta/written_time.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

#include <portus/text.hpp>

#include "js/date_parse.hpp"

namespace memoria::server::photo_meta {

namespace {

constexpr double kMaxPart = 1e9;		//これより大きな数は日付にならない
constexpr double kMaxYear = 30'000;

bool is_usable(double part) {
	return std::fabs(part) <= kMaxPart;		//NaN なら偽
}

//区切りの間の数。数でない所は NaN。年・月・日・時・分・秒より後ろは見ない
std::vector<double> split_numbers(std::string_view text) {
	constexpr std::size_t kParts = 6;
	std::vector<double> parts;
	std::size_t start = 0;
	while (parts.size() < kParts) {
		const std::size_t end = text.find_first_of("-: ", start);
		const std::string_view word = text.substr(start, end == std::string_view::npos ? end : end - start);
		parts.push_back(std::trunc(portus::js_number(word).value_or(std::numeric_limits<double>::quiet_NaN())));
		if (end == std::string_view::npos) break;
		start = end + 1;
	}
	return parts;
}

}

std::optional<std::int64_t> parse_written_time(std::string_view text) {
	using namespace std::chrono;
	const std::vector<double> parts = split_numbers(text);
	if (parts.size() < 3 || !std::ranges::all_of(parts.begin(), parts.begin() + 3, is_usable)) return std::nullopt;
	const double written_year = parts[0];
	const double months = parts[1] - 1;
	const int day_index = static_cast<int>(parts[2]) - 1;
	//2 桁の年は 1900 年代 (new Date(year, …) と同じ)
	const double full_year = (written_year >= 0 && written_year <= 99 ? 1900 + written_year : written_year) + std::floor(months / 12);
	if (std::fabs(full_year) > kMaxYear) return std::nullopt;
	const auto month_index = static_cast<unsigned>(months - 12 * std::floor(months / 12));
	const sys_days first{ year(static_cast<int>(full_year)) / month(month_index + 1) / 1 };
	std::int64_t wall_ms = milliseconds(first + days(day_index) - sys_days{}).count();

	//時・分・秒のどれかが、書かれているのに数でなければ 0 時、足りなければ日付にならない (exifr と同じ)
	const std::span<const double> time = std::span(parts).subspan(3);
	if (std::ranges::any_of(time, [](double part) { return std::isnan(part); })) return js::local_wall_to_utc(wall_ms);
	if (time.size() < 3 || !std::ranges::all_of(time, is_usable)) return std::nullopt;
	wall_ms += static_cast<std::int64_t>((time[0] * 3600 + time[1] * 60 + time[2]) * 1000);
	return js::local_wall_to_utc(wall_ms);
}

}
