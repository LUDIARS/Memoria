// Domain: web-frontend
#include "ui/workplace/screens.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/maps/place_fields.hpp"
#include "ui/workplace/editor_view.hpp"
#include "ui/workplace/list_view.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;
using workplace_screen::kPath;

namespace {

constexpr const char* kApi = "/api/work-locations";

Html detail(const Visit& visit, const Json& places) {
	const std::string opened = visit.query("open");
	if (opened.empty()) return {};
	const bool has_map = has_maps_key(visit);
	const bool starts_here = opened == workplace_screen::kPlaceHere;
	if (starts_here || opened == workplace_screen::kNewPlace) return workplace_screen::editor_view(Json(), starts_here, has_map);
	const std::vector<Json>& items = places.items();
	const auto found = std::ranges::find_if(items, [&](const Json& place) { return plain(place.at("id")) == opened; });
	return found == items.end() ? Html() : workplace_screen::editor_view(*found, false, has_map);
}

Reply show(Visit& visit) {
	const Json places = visit.get(kApi).at("items");
	const bool can_check_in = visit.get("/api/privacy/settings").at("settings").at("workplace_geo_enabled").as_bool();
	return visit.show({
		.tab = "database", .sub = "workplace", .body = workplace_screen::list_view(places, can_check_in), .detail = detail(visit, places),
		.styles = { "workplace.css", "maps.css" }, .scripts = { "place-picker.js", "workplace.js" }, .outside = maps_outside(visit),
	});
}

Json edited(const Form& form) {
	const std::string name = form.trimmed("name");
	if (name.empty()) throw std::invalid_argument("名前を入力してください");
	const std::optional<double> radius = form.number("radius_m");
	return Json::object({
		{ "name", name }, { "address", form.text_or_null("address") }, { "latitude", form.number_or_null("latitude") }, { "longitude", form.number_or_null("longitude") },
		{ "url", form.text_or_null("url") }, { "tags", form.text_or_null("tags") }, { "wifi_ssids", form.text_or_null("wifi_ssids") }, { "is_home", form.has("is_home") },
		{ "description", form.text_or_null("description") }, { "shareable", false }, { "radius_m", radius && *radius > 0 ? Json(*radius) : Json() },
	});
}

std::string api_of(const Visit& visit) {
	return std::string(kApi) + "/" + path_part(visit.variable("id"));
}

Reply add(Visit& visit) {
	visit.send("POST", kApi, edited(visit.form()));
	return visit.go(kPath, "場所を追加しました");
}

Reply save(Visit& visit) {
	visit.send("PATCH", api_of(visit), edited(visit.form()));
	return visit.go(kPath, "保存しました");
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return visit.go(kPath, "削除しました");
}

Reply check_in(Visit& visit) {
	const std::optional<double> latitude = visit.form().number("latitude");
	const std::optional<double> longitude = visit.form().number("longitude");
	if (!latitude || !longitude) throw std::invalid_argument("現在地を取れませんでした。ブラウザで位置情報を許可してください");
	const Json found = visit.send("POST", std::string(kApi) + "/checkin", Json::object({ { "latitude", *latitude }, { "longitude", *longitude } }));
	if (!found.at("matched").as_bool()) return visit.back(kPath, "近くに登録した作業場所がありません。「現在地から登録」で追加できます");
	return visit.back(kPath, "📍 " + found.at("workplace").at("name").as_string() + " (" + plain(found.at("distance_m")) + "m)");
}

}

void add_workplace_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/add", add);
	screens.act(path + "/checkin", check_in);
	screens.act(path + "/{id}/save", save);
	screens.act(path + "/{id}/delete", erase);
}

}
