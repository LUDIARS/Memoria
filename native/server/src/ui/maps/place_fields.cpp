// Domain: web-frontend
#include "ui/maps/place_fields.hpp"

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"

namespace memoria::server::ui {

using portus::Json;

namespace {

std::string maps_address(const std::string& lat, const std::string& lon) {
	return "https://www.google.com/maps?q=" + path_part(lat) + "," + path_part(lon);
}

Html map_part(bool has_map) {
	if (!has_map) return missing_maps_key();
	return html(R"(<details class="place-map" data-map-box><summary>🗺 地図で選ぶ</summary>
<div class="toolbar"><input type="search" data-search placeholder="店や場所の名前で探す" aria-label="店や場所の名前で探す"><button class="ghost" type="button" data-find>🔍 検索</button></div>
<ul class="place-results" data-results hidden></ul>
<div class="map" data-map></div>
<div class="toolbar"><button class="ghost small" type="button" data-nearby>📍 近くの施設名を出す</button></div>
<ul class="place-results" data-nearby-results hidden></ul>
<p class="muted">地図を押すか、ピンを動かすと、緯度と経度に入ります。</p></details>)");
}

}

bool has_maps_key(const Visit& visit) {
	return visit.get("/api/maps/config").at("hasKey").as_bool();
}

Outside maps_outside(const Visit& visit) {
	return has_maps_key(visit) ? Outside::google_maps : Outside::nothing;
}

Html missing_maps_key() {
	return html(R"(<p class="muted">Google の地図の鍵 (Google Maps API key) がまだありません。<a href="/ui/settings/api">設定 → 連携 / API key</a> で入れると、地図が出ます。</p>)");
}

Html place_fields(const PlaceFields& place) {
	const Html link = place.lat.empty() || place.lon.empty() ? Html() : outside_link(maps_address(place.lat, place.lon), "↗ Google マップで開く");
	return html(R"(<fieldset class="place-fields" data-place="{}"><legend>場所</legend>
<div class="place-numbers"><input type="number" step="any" name="{}" value="{}" placeholder="緯度" aria-label="緯度" data-lat><input type="number" step="any" name="{}" value="{}" placeholder="経度" aria-label="経度" data-lon></div>
<div class="toolbar"><button class="ghost small" type="button" data-here>📍 現在地</button><button class="ghost small" type="button" data-clear>クリア</button><span data-link>{}</span></div>
{}</fieldset>)",
		place.place_name, place.lat_name, place.lat, place.lon_name, place.lon, link, map_part(place.has_map));
}

Html maps_link(const Json& lat, const Json& lon, std::string_view label) {
	if (!lat.is_number() || !lon.is_number()) return html(R"(<span>{}</span>)", label);
	return outside_link(maps_address(plain(lat), plain(lon)), label);
}

}
