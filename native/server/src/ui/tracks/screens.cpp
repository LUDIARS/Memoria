// Domain: web-frontend
#include "ui/tracks/screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "http/reply.hpp"
#include "ui/format.hpp"
#include "ui/maps/place_fields.hpp"
#include "ui/parts.hpp"
#include "ui/tracks/day_records.hpp"
#include "ui/tracks/track_guides.hpp"
#include "ui/tracks/track_sources.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

using track_screen::kPath;

Reply show_part(const Visit& visit, const Html& body) {
	return visit.show({ .tab = "worklog", .sub = "tracks", .body = body, .styles = { "maps.css", "tracks.css" } });
}

Html hidden_note(const Visit& visit) {
	const Json settings = visit.get("/api/privacy/settings").at("settings");
	if (settings.at("tracks_visible").as_bool(true)) return {};
	return html(R"(<p class="panel">軌跡を表示しない設定です。<a href="/ui/settings/privacy">設定 → プライバシー / 表示</a> で変えられます。</p>)");
}

//"2026-01-02" の形でなければ今日
std::string asked_date(const Visit& visit) {
	const std::string date = visit.query("date");
	return !date.empty() && shifted_day(date, 0) == date ? date : today();
}

Reply show_all(const Visit& visit, const std::string& made_key) {
	const std::string date = asked_date(visit);
	const bool has_map = has_maps_key(visit);
	const Html body = html(R"({}{}<p id="track-live" class="track-live" data-live="waiting" role="status">つないでいます…</p>{}
<div class="track-columns"><div>{}{}</div><div>{}{}{}{}</div></div>)",
		hidden_note(visit), track_screen::day_head(visit, date), track_screen::map_part(visit, has_map),
		track_screen::stays(visit, date), track_screen::recent_fixes(visit),
		track_screen::recorded_days(visit, date), track_screen::gps_source(visit), track_screen::connection_to_load(), track_screen::ingest_key(visit, made_key));
	return visit.show({
		.tab = "worklog", .sub = "tracks", .body = body, .styles = { "maps.css", "tracks.css" }, .scripts = { "tracks.js" }, .help = track_screen::help(),
		.outside = has_map ? Outside::google_maps : Outside::nothing,
	});
}

Reply show(Visit& visit) {
	return show_all(visit, "");
}

Reply show_recent(Visit& visit) {
	return show_part(visit, track_screen::recent_fixes(visit));
}

Reply show_connection(Visit& visit) {
	return show_part(visit, track_screen::connection(visit));
}

Reply show_guide(Visit& visit) {
	return visit.show({ .tab = "worklog", .sub = "tracks", .popup = popup_box("📖 OwnTracks の設定のしかた", kPath, track_screen::owntracks_guide()), .styles = { "maps.css", "tracks.css" } });
}

//鍵の全体は、この応答の中だけに出す。どこにも控えを残さない
Reply make_key(Visit& visit) {
	const Json made = visit.send("POST", "/api/locations/settings/regenerate");
	Reply reply = show_all(visit, made.at("key").as_string());
	http::set_header(reply, "cache-control", "no-store");
	return reply;
}

Reply clear_key(Visit& visit) {
	visit.send("DELETE", "/api/locations/settings/key");
	return visit.back(kPath, "鍵をなくしました");
}

}

void add_track_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.show(path + "/recent", show_recent);
	screens.show(path + "/connection", show_connection);
	screens.show(path + "/guide", show_guide);
	screens.act(path + "/key/make", make_key);
	screens.act(path + "/key/clear", clear_key);
}

}
