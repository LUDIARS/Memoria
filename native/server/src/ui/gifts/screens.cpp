// Domain: web-frontend
#include "ui/gifts/screens.hpp"

#include <string>
#include <utility>

#include <portus/json.hpp>

#include "js/ascii_integer.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/gifts/gift_place.hpp"
#include "ui/gifts/gift_views.hpp"
#include "ui/page_slice.hpp"

namespace memoria::server::ui {

using namespace gift_screen;
using portus::Json;
using portus::Reply;

namespace {

constexpr int kBadRequest = 400;
constexpr double kUsualInsuranceRate = 0.15;

//要求に付ける今年 (JSON の数)
double current_year() {
	return js::parse_ascii_integer<int>(this_year()).value();
}

std::string api(const std::string& path) {
	return std::string(kApi) + path;
}

Html view_body(const Visit& visit, const GiftPlace& place) {
	if (place.view == "wishes") return wishes_panel(visit.get(api("/bookmarks")).at("bookmarks"), place, offset_of(visit.query("offset")));
	if (place.view == "advice") return advice_panel(visit.get(address(api("/suggestions/latest"), { { "year", place.year } })).at("suggestion"), place);
	if (place.view == "income") return income_panel(visit.get(api("/settings")));
	return gifts_panel(visit.get(address(api("/gifts"), { { "year", place.year } })).at("gifts"), visit.get("/api/plugins/furusato-nozei/trends?limit=500").at("points"), place);
}

Html help() {
	return html(R"(<h3>🎁 ふるさと納税</h3><h4>この画面で何ができるか</h4><p>控除の上限をおおよそで計算し、寄付した返礼品と、気になる品を溜めておけます。</p>
<ul><li><b>年収と控除</b>: 年収と家族を入れると、上限と残りの枠が出ます。</li><li><b>返礼品</b>: 発送の予定を入れておくと、時期になったら届いたかどうかを聞きます。</li>
<li><b>気になる品</b>: Chrome 拡張から入ります。寄付したら、額を入れて「寄付した」を押すと返礼品に移ります。</li><li><b>AI の提案</b>: 押したときだけ動きます。</li></ul>
<p class="muted">金額はどれもおおよそです。寄付そのものは、それぞれのサイトで行ってください。</p>)");
}

Reply show(Visit& visit) {
	const GiftPlace place = GiftPlace::of(visit);
	const Html view = view_body(visit, place);
	return visit.show({
		.tab = "userapps", .sub = "furusato", .body = html(R"({}<div id="gift-view">{}</div>)", summary_panel(visit.get(address(api("/summary"), { { "year", place.year } })), place), view),
		.styles = { "settings.css", "gifts.css" }, .help = help(),
	});
}

Reply add_gift(Visit& visit) {
	const Form& form = visit.form();
	const std::string municipality = form.trimmed("municipality");
	const std::string product_name = form.trimmed("product_name");
	const double amount = form.number("amount_yen").value_or(0);
	if (municipality.empty() || product_name.empty() || amount <= 0) throw Refused(kBadRequest, "自治体・返礼品の名前・寄付した額を入れてください");
	visit.send("POST", api("/gifts"), Json::object({
		{ "year", form.number("year").value_or(current_year()) }, { "municipality", municipality }, { "product_name", product_name }, { "category", form.text_or_null("category") }, { "amount_yen", amount },
		{ "donated_at", form.text_or_null("donated_at") }, { "expected_ship_start", form.text_or_null("expected_ship_start") }, { "expected_ship_end", form.text_or_null("expected_ship_end") },
	}));
	return visit.back(kPath, "「" + product_name + "」を記録しました");
}

std::string gift_address(const Visit& visit) {
	return api("/gifts/" + path_part(visit.variable("id")));
}

std::string wish_address(const Visit& visit) {
	return api("/bookmarks/" + path_part(visit.variable("id")));
}

Reply mark_arrived(Visit& visit) {
	const bool has_arrived = !visit.form().text("arrived").empty();
	visit.send("PATCH", gift_address(visit), Json::object({ { "arrived_at", has_arrived ? Json(today()) : Json() } }));
	return visit.back(kPath, has_arrived ? "届いた日を今日にしました" : "届いた印を外しました");
}

Reply delete_gift(Visit& visit) {
	visit.send("DELETE", gift_address(visit));
	return visit.back(kPath, "削除しました");
}

Reply mark_donated(Visit& visit) {
	const double amount = visit.form().number("amount_yen").value_or(0);
	if (amount <= 0) throw Refused(kBadRequest, "寄付した額を入れてください");
	visit.send("PATCH", wish_address(visit), Json::object({ { "status", "donated" }, { "amount_yen", amount }, { "year", current_year() } }));
	return visit.back(kPath, "返礼品に移しました");
}

Reply dismiss_wish(Visit& visit) {
	visit.send("PATCH", wish_address(visit), Json::object({ { "status", "dismissed" } }));
	return visit.back(kPath, "見送りにしました");
}

Reply delete_wish(Visit& visit) {
	visit.send("DELETE", wish_address(visit));
	return visit.back(kPath, "削除しました");
}

Reply ask_advice(Visit& visit) {
	visit.send("POST", api("/suggest"), Json::object({ { "year", visit.form().number("year").value_or(current_year()) } }));
	return visit.back(GiftPlace{ "advice", this_year() }.address(), "提案ができました");
}

Reply save_income(Visit& visit) {
	const Form& form = visit.form();
	const auto number = [&](const char* name) { return form.number(name).value_or(0); };
	const double rate = number("social_insurance_rate");
	const Json saved = visit.send("POST", api("/settings"), Json::object({
		{ "annual_income_yen", number("annual_income_yen") }, { "marital_status", form.text("marital_status") }, { "dependents_general", number("dependents_general") }, { "dependents_specific", number("dependents_specific") },
		{ "social_insurance_rate", rate == 0 ? kUsualInsuranceRate : rate }, { "other_deductions_yen", number("other_deductions_yen") },
	}));
	return visit.back(GiftPlace{ "income", this_year() }.address(), "控除の上限は、おおよそ " + yen(saved.at("limit").at("limitYen")) + " です");
}

}

void add_gift_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/income", save_income);
	screens.act(path + "/advice", ask_advice);
	screens.act(path + "/gifts/add", add_gift);
	screens.act(path + "/gifts/{id}/arrived", mark_arrived);
	screens.act(path + "/gifts/{id}/delete", delete_gift);
	screens.act(path + "/wishes/{id}/donated", mark_donated);
	screens.act(path + "/wishes/{id}/dismiss", dismiss_wish);
	screens.act(path + "/wishes/{id}/delete", delete_wish);
}

}
