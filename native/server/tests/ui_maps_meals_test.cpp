// Domain: web-frontend
//食事のフォームから API へ渡す本文と、地図を使う画面の部品。地図の JS は native/parity/ui-script.mjs で確かめる
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <portus/http.hpp>
#include <portus/json.hpp>

#include "http/reply.hpp"
#include "test.hpp"
#include "ui/api.hpp"
#include "ui/form.hpp"
#include "ui/format.hpp"
#include "ui/maps/place_fields.hpp"
#include "ui/meals/meal_cards.hpp"
#include "ui/meals/meal_forms.hpp"
#include "ui/parts.hpp"
#include "ui/visit.hpp"

using namespace memoria::server;
using portus::Json;
using portus::RequestContext;

namespace {

ui::Form form_of(std::string body) {
	RequestContext ctx;
	ctx.headers.add("content-type", "application/x-www-form-urlencoded");
	ctx.body = std::move(body);
	return ui::Form(ctx);
}

Json sample_meal() {
	return Json::object({
		{ "id", 3 }, { "photo_path", "3.jpg" }, { "eaten_at", "2026-01-02T03:04:05.000Z" }, { "description", "カレー" }, { "calories", 700 },
		{ "lat", 35.5 }, { "lon", 139.25 }, { "user_note", "メモ" }, { "ai_status", "done" }, { "updated_at", "2026-01-02 03:04:05" },
	});
}

//設定に鍵があるかだけを答える API
std::shared_ptr<const ui::Api> api_with_key(bool has_key) {
	http::Routes routes;
	routes.emplace_back("GET", "/api/maps/config", [has_key](RequestContext&) { return http::json_reply(Json::object({ { "apiKey", has_key ? "k" : "" }, { "hasKey", has_key } })); });
	routes.emplace_back("GET", "/api/privacy/settings", [](RequestContext&) { return http::json_reply(Json::object({ { "settings", Json::object({}) } })); });
	routes.emplace_back("GET", "/api/queue/items", [](RequestContext&) { return http::json_reply(Json::object({})); });
	return std::make_shared<const ui::Api>(std::move(routes), [](const std::string&, std::string_view, int, const portus::Logger&) {});
}

}

TEST(ui_input_time, "画面: 時刻の欄の値は、この PC の時間帯の分まで") {
	const std::string text = ui::input_time(Json("2026-01-02T03:04:05.000Z"));
	CHECK_EQ(text.size(), std::string_view("2026-01-02T03:04").size());
	CHECK_STR(ui::input_time(Json("2026-01-02 03:04:05")), text);
	CHECK_STR(ui::input_time(Json()), "");
	CHECK_STR(ui::input_time(Json("昨日")), "");
}

TEST(ui_day_bar_part, "画面: 日付の送りは、書けば決めた場所だけを差し替える") {
	CHECK(!ui::day_bar("/ui/diary", "2026-03-01").str().contains("data-part"));
	const std::string partial = ui::day_bar("/ui/x", "2026-03-01", "a b").str();
	CHECK(partial.contains("data-auto data-part=\"a b\"") && partial.contains("href=\"/ui/x?date=2026-02-28\" data-part=\"a b\""));
}

TEST(ui_meal_changes, "食事の画面: 触っていない欄は送らない。内容を直したら、手で入れたカロリーは、印のあるときだけ推定に戻す") {
	const Json meal = sample_meal();
	const std::string at = ui::input_time(meal.at("eaten_at"));
	const std::string place_and_note = "&lat=35.5&lon=139.25&user_note=%E3%83%A1%E3%83%A2&eaten_at=" + at;
	const auto changed = [&](const std::string& body) { return ui::meal_screen::changed_fields(form_of(body), meal).dump(); };
	const std::string same = "description=%E3%82%AB%E3%83%AC%E3%83%BC";
	CHECK_STR(changed(same + "&calories=700" + place_and_note), "{}");
	CHECK_STR(changed("description=a&calories=700" + place_and_note), R"({"user_corrected_description":"a","user_corrected_calories":null})");
	CHECK_STR(changed("description=a&calories=12" + place_and_note), R"({"user_corrected_description":"a","user_corrected_calories":12})");
	CHECK_STR(changed(same + "&calories=" + place_and_note), R"({"user_corrected_calories":null})");
	CHECK_STR(changed(same + "&calories=700&eaten_at=&lat=&lon=&user_note="), R"({"lat":null,"lon":null,"user_note":""})");
	Json by_hand = meal;
	by_hand.set("user_corrected_calories", 5);
	const auto changed_by_hand = [&](const std::string& body) { return ui::meal_screen::changed_fields(form_of(body), by_hand).dump(); };
	CHECK_STR(changed_by_hand("description=a&calories=5" + place_and_note), R"({"user_corrected_description":"a"})");
	CHECK_STR(changed_by_hand("description=a&calories=5&estimate=1" + place_and_note), R"({"user_corrected_description":"a","user_corrected_calories":null})");
	CHECK_THROWS(changed(same + "&calories=700&lat=1&lon="));
	CHECK_THROWS(changed(same + "&calories=700&lat=1&lon=x"));
}

TEST(ui_meal_card, "食事の画面: 札は、壊れた品の並びでも出る。待つ印は、近ごろ変わったものだけ") {
	Json meal = sample_meal();
	meal.set("description", "<b>");
	meal.set("additions_json", R"([{"name":"<i>","calories":50},{"name":"水","calories":null},5])");
	const std::string card = ui::meal_screen::meal_card(meal, {}).str();
	CHECK(card.contains("&lt;b&gt;") && card.contains("＋ &lt;i&gt;") && card.contains("<b>750 kcal</b>") && !card.contains("<i>"));
	CHECK(card.contains("data-refresh=\"\""));
	meal.set("additions_json", "[1");
	CHECK(ui::meal_screen::meal_card(meal, {}).str().contains("<b>700 kcal</b>"));
}

TEST(ui_maps, "画面: Google へつなげるのは、鍵のある地図の画面だけ") {
	const auto policy = [](bool has_key) {
		const auto api = api_with_key(has_key);
		const RequestContext ctx;
		const ui::Visit visit(*api, ctx);
		const portus::Reply page = visit.show({ .tab = "meals", .outside = ui::maps_outside(visit) });
		for (const auto& [name, value] : page.headers) {
			if (name == "content-security-policy") return value;
		}
		return std::string();
	};
	CHECK(!policy(false).contains("google"));
	const std::string open = policy(true);
	CHECK(open.contains("script-src 'self' 'unsafe-eval' https://*.googleapis.com") && open.contains("worker-src 'self' blob:") && open.contains("form-action 'self'"));
	const std::string scripts = open.substr(open.find("script-src"), open.find(';', open.find("script-src")) - open.find("script-src"));
	CHECK(!scripts.contains("'unsafe-inline'"));

	CHECK_STR(ui::maps_link(Json(1.5), Json(-2), "<地図>").str(), "<a href=\"https://www.google.com/maps?q=1.5,-2\" target=\"_blank\" rel=\"noopener noreferrer\">&lt;地図&gt;</a>");
	CHECK_STR(ui::maps_link(Json(), Json(1), "x").str(), "<span>x</span>");
	CHECK(!ui::place_fields({ .lat = "1", .lon = "2" }).str().contains("data-map-box"));
	CHECK(ui::place_fields({ .lat_name = "latitude", .has_map = true }).str().contains("name=\"latitude\""));
}
