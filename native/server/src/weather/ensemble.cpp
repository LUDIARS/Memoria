// Domain: environment-sensing
#include "weather/ensemble.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <utility>

#include <lapilli/js_math.hpp>

#include "js/date_parse.hpp"
#include "js/text.hpp"

namespace memoria::server::weather {

using portus::Json;

namespace {

constexpr std::size_t kHourLength = 13;		//"2026-06-09T14"
constexpr std::int64_t kStartedAlreadyMs = 30 * 60 * 1000;

struct Tally {
	int rain = 0;
	int total = 0;
	double chance_sum = 0;
	int chance_count = 0;
	std::optional<double> max_amount_mm;
	std::vector<std::string> rainy_sources;
};

void add(Tally& tally, const HourPoint& point, const std::string& source_id) {
	++tally.total;
	if (point.is_rain) {
		++tally.rain;
		tally.rainy_sources.push_back(source_id);
	}
	if (point.chance) {
		tally.chance_sum += *point.chance;
		++tally.chance_count;
	}
	if (point.amount_mm) tally.max_amount_mm = std::max(tally.max_amount_mm.value_or(0), *point.amount_mm);
}

Json or_null(const std::optional<double>& value) {
	return value ? Json(*value) : Json();
}

}

std::vector<EnsembleHour> aggregate(const std::vector<SourceForecast>& forecasts) {
	std::map<std::string, Tally> tallies;
	for (const SourceForecast& forecast : forecasts) {
		for (const HourPoint& point : forecast.points) add(tallies[js::slice_units(point.time, kHourLength) + ":00"], point, forecast.source_id);
	}
	std::vector<EnsembleHour> hours;
	for (auto& [hour, tally] : tallies) {
		hours.push_back({
			.hour = hour, .rain_votes = tally.rain, .total_votes = tally.total, .agreement = static_cast<double>(tally.rain) / tally.total,
			.average_chance = tally.chance_count > 0 ? std::optional(lapilli::js_math::js_round(tally.chance_sum / tally.chance_count)) : std::nullopt,
			.max_amount_mm = tally.max_amount_mm, .rainy_sources = std::move(tally.rainy_sources),
		});
	}
	return hours;
}

std::vector<EnsembleHour> hours_for_day(const std::vector<EnsembleHour>& hours, const std::string& date, std::int64_t now_ms) {
	std::vector<EnsembleHour> out;
	std::ranges::copy_if(hours, std::back_inserter(out), [&](const EnsembleHour& hour) {
		if (!hour.hour.starts_with(date)) return false;
		const std::optional<std::int64_t> starts_at = js::parse_date(hour.hour);
		return starts_at && *starts_at >= now_ms - kStartedAlreadyMs;
	});
	return out;
}

const EnsembleHour* rain_onset(const std::vector<EnsembleHour>& hours, double threshold) {
	const auto found = std::ranges::find_if(hours, [threshold](const EnsembleHour& hour) { return hour.agreement >= threshold; });
	return found == hours.end() ? nullptr : &*found;
}

Json to_json(const std::vector<EnsembleHour>& hours) {
	Json out = Json::array();
	for (const EnsembleHour& hour : hours) {
		Json rainy = Json::array();
		for (const std::string& source : hour.rainy_sources) rainy.push_back(source);
		out.push_back(Json::object({
			{ "hour", hour.hour }, { "votesRain", hour.rain_votes }, { "votesTotal", hour.total_votes }, { "agreement", hour.agreement },
			{ "avgPop", or_null(hour.average_chance) }, { "maxPrecipMm", or_null(hour.max_amount_mm) }, { "agreeSources", std::move(rainy) },
		}));
	}
	return out;
}

}
