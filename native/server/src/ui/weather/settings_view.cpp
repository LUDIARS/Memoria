// Domain: web-frontend
#include "ui/weather/settings_view.hpp"

#include <string>
#include <string_view>

#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/weather/screens.hpp"

namespace memoria::server::ui::weather_screen {

using portus::Json;

namespace {

//鍵は読み戻さない。入っているかだけを出す
Html key_input(std::string_view label, std::string_view name, bool is_set) {
	return html(R"(<label class="field">{} ({})<input type="password" name="{}" autocomplete="off" placeholder="{}"></label>)", label, is_set ? "設定済み" : "未設定", name, is_set ? "変えるときだけ入力" : "");
}

}

Html settings_view(const Json& config, const Json& sources) {
	const bool is_fixed = !config.at("fixed_lat").is_null();
	const Html release = !is_fixed ? Html() : html(R"(<div class="actions">{}</div>)", action_button({ .action = std::string(kPath) + "/settings/clear", .label = "場所を決めない (GPS を使う)" }));
	return detail_panel("天気の設定", kPath, html(R"(<form class="foundation-form" method="post" action="{}">
<p class="muted">緯度と経度を入れると、いつもそこの天気を見ます。決めていなければ、最後に届いた GPS の場所を使います。</p>
<label class="field">緯度<input type="number" step="any" min="-90" max="90" name="lat" value="{}" placeholder="例 35.6586"></label>
<label class="field">経度<input type="number" step="any" min="-180" max="180" name="lon" value="{}" placeholder="例 139.7454"></label>
<h3>🔑 予報サイトの API キー (任意)</h3><p class="muted">いつもの予報 (Open-Meteo) に鍵は要りません。ほかのサイトも合わせて確かめたいときだけ入れます。空の欄は変えません。</p>{}{}
<div class="actions"><button data-while="保存中…">保存</button></div></form>{})",
		Link(std::string(kPath) + "/settings"), plain(config.at("fixed_lat")), plain(config.at("fixed_lon")),
		key_input("OpenWeatherMap", "openweathermap_api_key", sources.at("has_openweathermap_key").as_bool()), key_input("WeatherAPI.com", "weatherapi_api_key", sources.at("has_weatherapi_key").as_bool()), release));
}

}
