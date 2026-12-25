// Domain: environment-sensing
#include "weather/sources.hpp"

#include <algorithm>
#include <exception>
#include <utility>

#include "chains/side_by_side.hpp"
#include "js/coerce.hpp"
#include "weather/provider.hpp"
#include "weather/source_answers.hpp"

namespace memoria::server::weather {

namespace {

using Points = std::vector<HourPoint>;

struct Call {
	const geo::Point& at;
	const SourceKeys& keys;
	const EnvLookup& env;
	const runtime::StopFlag& stop;
};

struct Source {
	SourceInfo info;
	Points (*ask)(const Call& call);
};

//Open-Meteo は 1 つの相手だが、予報モデルを変えると別々に作られた予報になる
Points ask_open_meteo(const Call& call, const std::string& model) {
	const std::string url = provider_base(Provider::open_meteo, call.env) + "/v1/forecast?" + form_encoded({
		{ "latitude", js::to_string(call.at.latitude) }, { "longitude", js::to_string(call.at.longitude) }, { "hourly", "precipitation,precipitation_probability,weather_code" },
		{ "timezone", "auto" }, { "forecast_days", "2" }, { "models", model },
	});
	return read_open_meteo(ask_provider("open-meteo(" + model + ")", url, {}, call.stop));
}

Points ask_metno(const Call& call) {
	const std::string url = provider_base(Provider::metno, call.env) + "/weatherapi/locationforecast/2.0/compact?lat=" + js::to_string(call.at.latitude) + "&lon=" + js::to_string(call.at.longitude);
	return read_metno(ask_provider("met.no", url, { { "User-Agent", call.keys.user_agent } }, call.stop));
}

Points ask_openweathermap(const Call& call) {
	const std::string url = provider_base(Provider::openweathermap, call.env) + "/data/2.5/forecast?" + form_encoded({
		{ "lat", js::to_string(call.at.latitude) }, { "lon", js::to_string(call.at.longitude) }, { "appid", call.keys.openweathermap }, { "units", "metric" },
	});
	return read_openweathermap(ask_provider("openweathermap", url, {}, call.stop));
}

Points ask_weatherapi(const Call& call) {
	const std::string url = provider_base(Provider::weatherapi, call.env) + "/v1/forecast.json?" + form_encoded({
		{ "key", call.keys.weatherapi }, { "q", js::to_string(call.at.latitude) + "," + js::to_string(call.at.longitude) }, { "days", "2" }, { "aqi", "no" }, { "alerts", "no" },
	});
	return read_weatherapi(ask_provider("weatherapi", url, {}, call.stop));
}

const std::vector<Source>& registry() {
	static const std::vector<Source> kSources = {
		{ { "open-meteo-ecmwf", "Open-Meteo (ECMWF)" }, [](const Call& call) { return ask_open_meteo(call, "ecmwf_ifs04"); } },
		{ { "open-meteo-gfs", "Open-Meteo (GFS)" }, [](const Call& call) { return ask_open_meteo(call, "gfs_seamless"); } },
		{ { "open-meteo-icon", "Open-Meteo (ICON)" }, [](const Call& call) { return ask_open_meteo(call, "icon_seamless"); } },
		{ { "open-meteo-jma", "Open-Meteo (気象庁)" }, [](const Call& call) { return ask_open_meteo(call, "jma_seamless"); } },
		{ { "metno", "MET Norway" }, ask_metno },
		{ { "openweathermap", "OpenWeatherMap", true, false }, ask_openweathermap },
		{ { "weatherapi", "WeatherAPI.com", false, true }, ask_weatherapi },
	};
	return kSources;
}

const Source* find_source(std::string_view id) {
	const auto found = std::ranges::find_if(registry(), [id](const Source& source) { return source.info.id == id; });
	return found == registry().end() ? nullptr : &*found;
}

//本体が終わるときの打ち切り (runtime::Stopped) は、そのまま外へ出る
SourceForecast ask_one(const Source& source, const Call& call) {
	try {
		return { .source_id = source.info.id, .points = source.ask(call) };
	} catch (const std::exception& error) {
		return { .source_id = source.info.id, .error = error.what() };
	}
}

}

const std::vector<SourceInfo>& all_sources() {
	static const std::vector<SourceInfo> kInfos = [] {
		std::vector<SourceInfo> infos;
		for (const Source& source : registry()) infos.push_back(source.info);
		return infos;
	}();
	return kInfos;
}

bool is_known_source(std::string_view id) {
	return find_source(id) != nullptr;
}

std::vector<std::string> default_source_ids() {
	std::vector<std::string> ids;
	for (const SourceInfo& source : all_sources()) {
		if (!source.needs_openweathermap_key && !source.needs_weatherapi_key) ids.push_back(source.id);
	}
	return ids;
}

bool is_available(const SourceInfo& source, const SourceKeys& keys) {
	return !(source.needs_openweathermap_key && keys.openweathermap.empty()) && !(source.needs_weatherapi_key && keys.weatherapi.empty());
}

std::vector<SourceForecast> ask_sources(const geo::Point& at, const SourceKeys& keys, const std::vector<std::string>& ids, const EnvLookup& env, chains::Step& step) {
	const runtime::StopFlag stop = step.stop();
	const Call call{ at, keys, env, stop };
	std::vector<const Source*> asked;
	for (const std::string& id : ids) {
		const Source* source = find_source(id);
		if (source && is_available(source->info, keys)) asked.push_back(source);
	}
	const auto part_of = [](const Source& source) { return chains::Part{ .name = "source", .key = source.info.id, .is_required = false, .failure = "source-unavailable" }; };
	for (const Source* source : asked) step.plan(part_of(*source));
	std::vector<SourceForecast> forecasts(asked.size());
	chains::side_by_side(asked.size(), asked.size(), [&](std::size_t i) {
		(void)step.attempt(part_of(*asked[i]), [&](chains::Step& unit) {
			forecasts[i] = ask_one(*asked[i], call);
			if (forecasts[i].error) throw chains::Failure("source-unavailable", true, *forecasts[i].error);
			unit.result(portus::Json::object({ { "points", forecasts[i].points.size() } }));
		});
	});
	return forecasts;
}

}
