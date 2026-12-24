// Domain: web-frontend
#include "ui/tracks/day_records.hpp"

#include <cmath>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/maps/place_fields.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::track_screen {

using portus::Json;

namespace {

//日付を変えたら差し替える場所。地図は作り直さず、tracks.js が描き直す
constexpr std::string_view kDayParts = "track-day track-stays track-days";
constexpr int kPlaceDigits = 5;

Html place_line(const Json& fix) {
	const std::string& name = fix.at("place_name").as_string();
	const std::string& address = fix.at("place_address").as_string();
	if (name.empty() && address.empty()) return html(R"(<div class="muted">(場所を調べ中…)</div>)");
	const Html shown_name = name.empty() ? Html() : html(R"(<b>{}</b> )", name);
	return html(R"(<div>{}<span class="muted">{}</span></div>)", shown_name, address);
}

std::string accuracy_and_speed(const Json& fix) {
	const Json& accuracy = fix.at("accuracy_m");
	const Json& speed = fix.at("velocity_kmh");
	return (accuracy.is_number() ? "±" + fixed(accuracy.as_number(), 0) + "m " : "") + (speed.is_number() ? fixed(speed.as_number(), 0) + "km/h" : "");
}

Html fix_row(const Json& fix) {
	const Json& lat = fix.at("lat");
	const Json& lon = fix.at("lon");
	const std::string& device = fix.at("device_id").as_string();
	return html(R"(<li class="fix" data-lat="{}" data-lon="{}"><time>{}</time>{}<div class="muted">{} · {} {}</div></li>)",
		plain(lat), plain(lon), date_time(fix.at("recorded_at")), place_line(fix), device.empty() ? "?" : device,
		maps_link(lat, lon, fixed(lat.as_number(), kPlaceDigits) + "," + fixed(lon.as_number(), kPlaceDigits)), accuracy_and_speed(fix));
}

std::string counts_text(const Json& counts) {
	std::string out;
	for (const auto& [kind, count] : counts.members()) out += (out.empty() ? "" : " / ") + kind + ": " + plain(count);
	return out;
}

Html stay_row(const Json& stay) {
	const bool is_home = stay.at("is_home").as_bool();
	const std::string counts = is_home ? counts_text(stay.at("activity_counts")) : "";
	const std::string& place = stay.at("workplace_name").as_string();
	return html(R"(<li>{}〜{} ({}) {} {} {} <span class="muted">{}</span></li>)",
		clock(stay.at("started_at")), clock(stay.at("ended_at")), minutes(stay.at("duration_min").as_number()), is_home ? "🏠" : "🏢", place.empty() ? "?" : place,
		stay.at("is_working").as_bool() ? badge("仕事中", "good") : badge("休息", "plain"), counts);
}

}

Html day_head(const Visit& visit, std::string_view date) {
	const Json settings = visit.get("/api/tracks/settings");
	return html(R"(<section id="track-day" data-date="{}" data-decimate="{}" data-line="{}">{}<p class="track-stats" data-stats>読み込み中…</p></section>)",
		date, plain(settings.at("decimate_meters")), settings.at("show_polyline").as_bool() ? "true" : "false", day_bar(kPath, date, kDayParts));
}

Html map_part(const Visit& visit, bool has_map) {
	if (!has_map) return html(R"(<div class="panel">{}<p class="muted">下の記録の数字を押すと、Google マップで開けます。</p></div>)", missing_maps_key());
	//点の無い日は、最後に届いた所を真ん中にする
	const Json latest = visit.get("/api/locations/latest").at("point");
	return html(R"(<div id="track-map" class="map track-map" data-lat="{}" data-lon="{}"></div>
<p class="track-legend muted"><span class="walk">歩き</span><span class="fast">乗り物</span><span class="still">止まっている</span><span class="start">始まり</span><span class="end">終わり</span></p>)", plain(latest.at("lat")), plain(latest.at("lon")));
}

Html stays(const Visit& visit, std::string_view date) {
	Html rows;
	const Json found = visit.get(address("/api/work-sessions", { { "date", date } }));
	for (const Json& stay : found.at("items").items()) rows += stay_row(stay);
	const Html body = rows.empty() ? html(R"(<p class="muted">登録した作業場所に 1 時間以上いた記録はありません。</p>)") : html(R"(<ul class="stays">{}</ul>)", rows);
	return html(R"(<section id="track-stays" class="panel"><h3>🛠 作業場所にいた時間</h3>{}</section>)", body);
}

Html recent_fixes(const Visit& visit) {
	Html rows;
	const Json recent = visit.get("/api/locations/recent?limit=50");
	for (const Json& fix : recent.at("points").items()) rows += fix_row(fix);
	const Html body = rows.empty() ? html(R"(<p class="muted">まだ記録がありません。</p>)") : html(R"(<ul class="fixes">{}</ul>)", rows);
	//点が届くと、tracks.js が data-refresh に数を入れて、ここだけを取り直す
	return html(R"(<section id="track-recent" class="panel" data-refresh="" data-from="/ui/worklog/tracks/recent"><h3>📍 届いた点 (新しい 50 件)</h3>{}</section>)", body);
}

Html recorded_days(const Visit& visit, std::string_view date) {
	Html rows;
	const Json found = visit.get("/api/locations/days?limit=180");
	for (const Json& item : found.at("days").items()) {
		const std::string& day = item.at("day").as_string();
		rows += html(R"(<li><a class="{}" href="{}" data-part="{}">{}</a><span class="muted">{} 点</span></li>)",
			day == date ? "active" : "", Link(address(kPath, { { "date", day } })), kDayParts, calendar_day(day), grouped(item.at("points").as_number()));
	}
	const Html body = rows.empty() ? html(R"(<p class="muted">まだ記録がありません。</p>)") : html(R"(<ul class="track-days">{}</ul>)", rows);
	return html(R"(<section id="track-days" class="panel" data-refresh=""><h3>記録のある日</h3>{}</section>)", body);
}

}
