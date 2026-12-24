// Domain: web-frontend
#include "ui/weather/screens.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/weather/rain_view.hpp"
#include "ui/weather/settings_view.hpp"
#include "ui/weather/today_view.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;
using weather_screen::kPath;

namespace {

constexpr int kBadRequest = 400;
constexpr int kNotFound = 404;
constexpr const char* kSettings = "settings";

//緯度と経度を書かないと、API は 0, 0 の天気を返す。数でない値を書くと「指定なし」と読まれ、決めた場所か GPS が使われる
constexpr const char* kUnspecified = "auto";

struct Parts {
	Html today = weather_screen::today_waiting(std::string(kPath) + "/today");
	Json briefing = {};
	Json ensemble = {};
	Html detail = {};
};

Reply show_parts(const Visit& visit, const Parts& parts) {
	const Json decisions = visit.get("/api/blackbox/decisions?status=pending_review&limit=20").at("items");
	return visit.show({
		.tab = "database", .sub = "weather",
		.body = html(R"(<div class="toolbar"><form class="inline" method="post" action="{}" data-part="weather-today"><button class="ghost" data-while="取っています…">↻ 今日の天気を取り直す</button></form><a class="button ghost" href="{}" data-part="detail">📍 場所と API キー</a></div>{}{}{}{})",
			Link(std::string(kPath) + "/refresh"), Link(address(kPath, { { "open", kSettings } })), parts.today, weather_screen::rain_part(parts.briefing), weather_screen::ensemble_part(parts.ensemble), weather_screen::review_part(decisions)),
		.detail = parts.detail, .styles = { "weather.css" },
	});
}

//API の断りの文を、次に何をすればよいか分かる文にする
std::string friendly(const Refused& refused) {
	if (refused.status() == kBadRequest) return "どこの天気を見るかが決まっていません。「場所と API キー」で緯度と経度を入れてください。";
	if (refused.status() == kNotFound) return "天気の機能が切られています。";
	return refused.what();
}

Json asked(const Visit& visit, const std::string& api) {
	try {
		return visit.get(api);
	} catch (const Refused& refused) {
		throw Refused(refused.status(), friendly(refused));
	}
}

std::string today_api(bool is_forced) {
	return address("/api/weather/today", { { "lat", kUnspecified }, { "lon", kUnspecified }, { "force", is_forced ? "1" : "" } });
}

Html today_part(const Visit& visit, bool is_forced) {
	try {
		return weather_screen::today_view(asked(visit, today_api(is_forced)));
	} catch (const Refused& refused) {
		return weather_screen::today_failure(refused.what());
	}
}

Reply show(Visit& visit) {
	const bool is_open = visit.query("open") == kSettings;
	return show_parts(visit, { .detail = is_open ? weather_screen::settings_view(visit.get("/api/weather/config"), visit.get("/api/weather/sources")) : Html() });
}

Reply show_today(Visit& visit) {
	return show_parts(visit, { .today = today_part(visit, false) });
}

Reply refresh(Visit& visit) {
	return show_parts(visit, { .today = today_part(visit, true) });
}

Reply check_rain(Visit& visit) {
	return show_parts(visit, { .briefing = asked(visit, "/api/weather/briefing") });
}

Reply compare(Visit& visit) {
	return show_parts(visit, { .ensemble = asked(visit, address("/api/weather/ensemble", { { "lat", kUnspecified }, { "lon", kUnspecified } })) });
}

Reply give_verdict(Visit& visit) {
	visit.send("POST", "/api/blackbox/decisions/" + path_part(visit.variable("id")) + "/verdict", Json::object({ { "verdict", visit.form().text("verdict") } }));
	return visit.go(kPath, "記録しました");
}

//新しい場所の予報を取っておく。取れなくても、設定は保存できている
Reply return_with_new_forecast(const Visit& visit, const std::string& notice) {
	(void)visit.call("GET", today_api(true));
	return visit.go(kPath, notice);
}

std::optional<Json> sent_position(const Form& form) {
	const Json latitude = form.number_or_null("lat");
	const Json longitude = form.number_or_null("lon");
	if (latitude.is_null() && longitude.is_null()) return std::nullopt;
	if (latitude.is_null() || longitude.is_null()) throw std::invalid_argument("緯度と経度の両方を数で入れてください");
	return Json::object({ { "lat", latitude }, { "lon", longitude } });
}

Json sent_keys(const Form& form) {
	Json keys = Json::object();
	for (const char* name : { "openweathermap_api_key", "weatherapi_api_key" }) {
		if (std::string key = form.trimmed(name); !key.empty()) keys.set(name, std::move(key));
	}
	return keys;
}

Reply save_settings(Visit& visit) {
	const std::optional<Json> position = sent_position(visit.form());
	const Json keys = sent_keys(visit.form());
	if (!position && keys.members().empty()) throw std::invalid_argument("変えたところがありません");
	if (position) visit.send("PATCH", "/api/weather/config", *position);
	if (!keys.members().empty()) visit.send("PATCH", "/api/weather/sources", keys);
	return return_with_new_forecast(visit, "保存しました");
}

Reply clear_position(Visit& visit) {
	visit.send("PATCH", "/api/weather/config", Json::object({ { "lat", nullptr }, { "lon", nullptr } }));
	return return_with_new_forecast(visit, "GPS の場所を使うようにしました");
}

}

void add_weather_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.show(path + "/today", show_today);
	screens.act(path + "/refresh", refresh);
	screens.act(path + "/rain", check_rain);
	screens.act(path + "/ensemble", compare);
	screens.act(path + "/decisions/{id}", give_verdict);
	screens.act(path + "/settings", save_settings);
	screens.act(path + "/settings/clear", clear_position);
}

}
