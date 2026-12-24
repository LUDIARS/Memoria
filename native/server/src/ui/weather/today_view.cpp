// Domain: web-frontend
#include "ui/weather/today_view.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/util.hpp>

#include "js/date_parse.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/weather/weather_text.hpp"

namespace memoria::server::ui::weather_screen {

using portus::Json;

namespace {

constexpr std::size_t kShownHours = 12;
constexpr std::int64_t kHalfHourMs = 30 * 60 * 1000;		//いまの時間の分は、半分を過ぎるまで出す

Html frame(const Html& body) {
	return html(R"(<section id="weather-today" class="panel">{}</section>)", body);
}

//0.0 を足して、-0.4 が "-0" になるのを避ける
std::string degrees(const Json& value) {
	return value.is_number() ? fixed(std::round(value.as_number()) + 0.0, 0) + "℃" : std::string(kNothing);
}

std::string rain_text(const Json& summary) {
	if (summary.at("is_raining_now").as_bool()) return "🌧 降っています";
	const std::string& next = summary.at("next_rain_start").as_string();
	return next.empty() ? "今日は雨なし" : "⛈ " + hour_text(next) + " ごろから雨の予報";
}

std::string_view source_label(const std::string& source) {
	return source == "gps" ? "いまいる場所" : source == "fixed" ? "決めた場所" : source == "cache" ? "少し前に取った予報" : std::string_view(source);
}

const Json& at_index(const Json& column, std::size_t index) {
	static const Json kNone;
	return index < column.items().size() ? column.items()[index] : kNone;
}

Html hour_cell(const Json& hourly, std::size_t index) {
	const std::string& time = hourly.at("time").items()[index].as_string();
	const Json& chance = at_index(hourly.at("precipitation_probability"), index);
	return html(R"(<li><span class="muted">{}</span><span class="weather-icon">{}</span><b>{}</b><span class="weather-chance">{}</span></li>)", hour_text(time), icon_of(at_index(hourly.at("weather_code"), index)),
		degrees(at_index(hourly.at("temperature"), index)), chance.as_number() > 0 ? plain(chance) + "%" : "");
}

Html coming_hours(const Json& hourly) {
	const std::int64_t now = portus::now_ms();
	const std::vector<Json>& times = hourly.at("time").items();
	Html out;
	std::size_t shown = 0;
	for (std::size_t index = 0; index < times.size() && shown < kShownHours; ++index) {
		const std::optional<std::int64_t> at = js::parse_date(times[index].as_string());
		if (!at || *at < now - kHalfHourMs) continue;
		out += hour_cell(hourly, index);
		shown += 1;
	}
	return shown > 0 ? html(R"(<ol class="weather-hours" aria-label="これからの 12 時間">{}</ol>)", out) : Html();
}

}

Html today_waiting(std::string_view address) {
	return html(R"(<section id="weather-today" class="panel" data-load="{}"><h2>🌤 今日の天気</h2><p class="pulse muted">予報を取っています…</p></section>)", address);
}

Html today_view(const Json& card) {
	const Json& summary = card.at("summary");
	const Json& rain = summary.at("precipitation_sum");
	const bool is_raining = summary.at("is_raining_now").as_bool();
	return frame(html(R"(<div class="toolbar"><h2>今日の天気: {} {}</h2>{}<span class="grow"></span><span class="muted">{} の予報</span></div>
<dl class="facts weather-facts"><dt>最高 / 最低</dt><dd>{} / {}</dd><dt>降水の合計</dt><dd>{}</dd><dt>雨</dt><dd>{}</dd><dt>場所</dt><dd>{}, {} ({})</dd></dl>{})",
		summary.at("icon").as_string(), summary.at("label").as_string(), is_raining ? badge("雨", "busy") : Html(), date_time_of(card.at("fetched_at").as_number()),
		degrees(summary.at("temp_max")), degrees(summary.at("temp_min")), rain.is_number() ? fixed(rain.as_number(), 1) + " mm" : std::string(kNothing), rain_text(summary),
		fixed(card.at("lat").as_number(), 3), fixed(card.at("lon").as_number(), 3), source_label(card.at("source").as_string()), coming_hours(card.at("forecast").at("hourly"))));
}

Html today_failure(std::string_view reason) {
	return frame(html(R"(<h2>🌤 今日の天気</h2><p class="failure">{}</p>)", reason));
}

}
