// Domain: web-frontend
#include "ui/transit/screens.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"
#include "ui/transit/ride_views.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;
using transit_screen::kRides;
using transit_screen::RidePlace;

namespace {

constexpr const char* kSearch = "/ui/transit/search";
constexpr const char* kApi = "/api/transit/rides";

Reply show_transit(const Visit& visit, std::string_view sub, const Html& body, const Html& detail = {}) {
	return visit.show({ .tab = "transit", .sub = sub, .body = body, .detail = detail, .styles = { "transit.css" }, .scripts = { "transit.js" } });
}

//駅の候補は transit.js が、打つたびに datalist へ入れる。「開く」も、押した時に transit.js が Google Maps を別の窓で開く
Html search_form(const std::string& from, const std::string& to) {
	return html(R"(<section class="panel"><form class="foundation-form" method="get" action="{}" data-route data-part="route"><div class="route-ends">
<label class="field">出発<input type="text" name="from" value="{}" list="stations-from" data-stations autocomplete="off" placeholder="駅の名前か住所" required></label><datalist id="stations-from"></datalist>
<label class="field">到着<input type="text" name="to" value="{}" list="stations-to" data-stations autocomplete="off" placeholder="駅の名前か住所" required></label><datalist id="stations-to"></datalist></div>
<div class="actions"><button>🗺 Google Maps で経路を開く</button></div></form>
<p class="muted">候補は、いまいる場所に近い駅と大きな駅から出します。乗り換えと時刻は Google Maps で確かめてください。</p></section>)", Link(kSearch), from, to);
}

Html route(const std::string& from, const std::string& to) {
	if (from.empty() || to.empty()) return html(R"(<div id="route"></div>)");
	const std::string maps = "https://www.google.com/maps/dir/?api=1&origin=" + path_part(from) + "&destination=" + path_part(to) + "&travelmode=transit";
	return html(R"(<section id="route" class="panel"><h2>🗺 {} → {}</h2><p>{}</p><p class="muted">乗ったら、下のボタンで乗車の記録に残せます。</p>
<form class="actions" method="post" action="{}" data-part="notices">{}{}<button class="ghost">✅ この区間に乗ったと記録</button></form></section>)",
		from, to, outside_link(maps, "Google Maps で経路を見る ↗"), Link(std::string(kSearch) + "/record"), hidden_field("from_station", from), hidden_field("to_station", to));
}

Reply show_search(Visit& visit) {
	const std::string from = visit.query("from");
	const std::string to = visit.query("to");
	return show_transit(visit, "search", html(R"({}{})", search_form(from, to), route(from, to)));
}

Reply show_rides(Visit& visit) {
	const RidePlace place{ .date = visit.query("date"), .is_adding = visit.query("open") == "new" };
	const Json rides = visit.get(address(kApi, { { "date", place.date } })).at("items");
	return show_transit(visit, "rides", ride_list(rides, place), place.is_adding ? ride_form(place) : Html());
}

//空の欄と 0 は送らない
void record(Visit& visit) {
	const Form& form = visit.form();
	Json ride = Json::object();
	for (const char* name : { "from_station", "to_station", "line_name", "train_type", "departure_at", "arrival_at", "notes" }) {
		if (std::string value = form.trimmed(name); !value.empty()) ride.set(name, std::move(value));
	}
	for (const char* name : { "fare_yen", "duration_min" }) {
		if (const std::optional<double> value = form.number(name); value && *value != 0) ride.set(name, *value);
	}
	if (!ride.find("from_station") || !ride.find("to_station")) throw std::invalid_argument("出発の駅と到着の駅を入力してください");
	visit.send("POST", kApi, ride);
}

Reply record_searched(Visit& visit) {
	record(visit);
	return visit.back(kSearch, "🚆 乗車を記録しました");
}

Reply add_ride(Visit& visit) {
	record(visit);
	return visit.go(kRides, "🚆 乗車を記録しました");
}

Reply detect(Visit& visit) {
	const Json found = visit.send("POST", "/api/transit/detect");
	return visit.back(kRides, "🛰 " + plain(found.at("inserted")) + " 件を追加しました (見つけた乗車 " + plain(found.at("windows")) + "、もうあるもの " + plain(found.at("skipped_dup")) + ")");
}

Reply erase(Visit& visit) {
	visit.send("DELETE", std::string(kApi) + "/" + path_part(visit.variable("id")));
	return visit.back(kRides, "削除しました");
}

}

void add_transit_screens(Screens& screens) {
	screens.show(kSearch, show_search);
	screens.show(kRides, show_rides);
	screens.act(std::string(kSearch) + "/record", record_searched);
	screens.act(std::string(kRides) + "/add", add_ride);
	screens.act(std::string(kRides) + "/detect", detect);
	screens.act(std::string(kRides) + "/{id}/delete", erase);
}

}
