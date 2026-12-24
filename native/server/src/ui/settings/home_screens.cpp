// Domain: web-frontend
#include "ui/settings/home_screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "http/reply.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/notice.hpp"
#include "ui/settings/line_panels.hpp"
#include "ui/settings/presence_rules.hpp"
#include "ui/settings/setting_fields.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;
using presence_screen::kPath;

namespace {

constexpr const char* kApi = "/api/home-presence";
constexpr int kFirstFailure = 400;

std::string state_text(const Json& status) {
	const Json& home = status.at("home");
	if (home.is_null()) return "自宅がまだ決まっていません。作業場所で自宅に印を付けるか、天気の場所を決めてください。";
	const std::string& zone = status.at("zone").as_string();
	const Json& age = status.at("gpsAgeMin");
	return "自宅: " + (home.at("source").as_string() == "work_location" ? "作業場所「" + home.at("name").as_string() + "」" : std::string("天気で決めた場所")) + " (半径 " + plain(home.at("radiusM")) + " m) / いま: "
		+ (zone == "home" ? "自宅" : zone == "near" ? "近く" : zone == "away" ? "外" : "まだ分かりません") + " / " + (age.is_null() ? "位置の記録なし" : "いちばん新しい位置は " + plain(age) + " 分前");
}

Html presence_panel(const Json& presence) {
	const Json& config = presence.at("config");
	Html numbers = number_field({ .name = "nearRadiusM", .label = "「近く」の半径 (m)", .value = plain(config.at("nearRadiusM")), .min = "300", .max = "5000" });
	numbers += number_field({ .name = "hysteresisM", .label = "境目の余裕 (m)", .value = plain(config.at("hysteresisM")), .min = "0", .max = "300" });
	numbers += number_field({ .name = "staleMin", .label = "これより古い位置では決めない (分)", .value = plain(config.at("staleMin")), .min = "1", .max = "120" });
	numbers += number_field({ .name = "cooldownMin", .label = "同じ知らせを、次に出すまで (分)", .value = plain(config.at("cooldownMin")), .min = "0", .max = "180" });
	return setting_form({ .id = "presence", .title = "🏠 帰宅と出発", .action = kPath,
		.fields = html(R"(<p class="muted">家の近くに来た・家に着いた・家を出た、をきっかけに、一言と条件に合うタスクを LINE や Discord へ送ります。</p><p>{}</p>{}<div class="fields">{}</div>)",
			state_text(presence.at("status")), check_field("enabled", "帰宅と出発を見張る", config.at("enabled").as_bool()), numbers) });
}

Reply show_all(const Visit& visit, const IssuedRelay& issued) {
	const Json presence = visit.get(kApi);
	Html body = presence_panel(presence);
	body += presence_screen::rules_panel(presence, visit.query("add") == "1");
	body += line_panel(visit.get("/api/line/settings"));
	body += line_relay_panel(visit.get("/api/line/relay"), issued);
	return visit.show({ .tab = "settings", .sub = "home", .body = body, .styles = { "settings.css" } });
}

Reply show(Visit& visit) {
	return show_all(visit, {});
}

//Number(欄の値)。空は 0 (API が範囲に収める)
Json number_of(const Form& form, const char* name) {
	return form.number(name).value_or(0);
}

Reply save_presence(Visit& visit) {
	const Form& form = visit.form();
	visit.send("PUT", kApi, Json::object({ { "config", Json::object({
		{ "enabled", form.has("enabled") }, { "nearRadiusM", number_of(form, "nearRadiusM") }, { "hysteresisM", number_of(form, "hysteresisM") }, { "staleMin", number_of(form, "staleMin") }, { "cooldownMin", number_of(form, "cooldownMin") },
	}) } }));
	return visit.go(kPath, "保存しました");
}

//決まりを 1 つ書き、書いたあとの全部の決まりを返す
Json put_rule(Visit& visit, const std::string& id, const Json& rule) {
	const Json rules = presence_screen::with_rule(visit.get(kApi).at("rules"), id, rule);
	return visit.send("PUT", kApi, Json::object({ { "rules", rules } })).at("rules");
}

Reply save_rule(Visit& visit) {
	const std::string id = visit.form().text("id");
	(void)put_rule(visit, id, presence_screen::rule_from(visit.form(), id));
	return visit.go(kPath, "知らせを保存しました");
}

Reply remove_rule(Visit& visit) {
	(void)put_rule(visit, visit.form().text("id"), {});
	return visit.go(kPath, "知らせを消しました");
}

//送れなかった理由。送り先ごとの結果があれば、それを並べる
std::string failure_text(const Json& answer) {
	std::string out = answer.at("reason").as_string();
	for (const Json& result : answer.at("results").items()) {
		if (const std::string& reason = result.at("reason").as_string(); !reason.empty()) out += (out.empty() ? "" : "、") + reason;
	}
	return "保存しましたが、送れませんでした: " + (out.empty() ? "理由は分かりません" : out);
}

//番号が決まるように、保存してから送る
Reply test_rule(Visit& visit) {
	std::string id = visit.form().text("id");
	const Json rules = put_rule(visit, id, presence_screen::rule_from(visit.form(), id));
	if (id.empty()) id = rules.items().back().at("id").as_string();
	const Reply reply = visit.call("POST", std::string(kApi) + "/rules/" + path_part(id) + "/test", Json::object());
	const Json answer = Json::parse(reply.body);
	if (reply.status >= kFirstFailure) {		//決まりは保存できているので、画面はそのまま進めて、わけだけを出す
		Reply next = visit.go(kPath);
		http::set_header(next, "set-cookie", notice_cookie({ .text = failure_text(answer), .is_warning = true }));
		return next;
	}
	std::string sent;
	for (const Json& result : answer.at("results").items()) {
		if (result.at("ok").as_bool()) sent += std::string(sent.empty() ? "" : "・") + (result.at("kind").as_string() == "line" ? "LINE" : "Discord");
	}
	return visit.go(kPath, "送りました (" + sent + "、タスク " + plain(answer.at("count")) + " 件)");
}

Reply save_line(Visit& visit) {
	visit.send("PUT", "/api/line/settings", Json::object({ { "token", visit.form().text("token") }, { "to", visit.form().text("to") } }));
	return visit.go(kPath, "LINE の設定を保存しました");
}

Reply clear_line(Visit& visit) {
	visit.send("PUT", "/api/line/settings", Json::object({ { "clearToken", true } }));
	return visit.go(kPath, "LINE のトークンを消しました");
}

Reply test_line(Visit& visit) {
	visit.send("POST", "/api/line/test", Json::object());
	return visit.go(kPath, "LINE に送りました");
}

//トークンと数字は、この応答の中だけに出す
Reply show_issued(const Visit& visit, const IssuedRelay& issued) {
	Reply reply = show_all(visit, issued);
	http::set_header(reply, "cache-control", "no-store");
	return reply;
}

Reply issue_relay_token(Visit& visit) {
	return show_issued(visit, { .token = visit.send("POST", "/api/line/relay/token", Json::object()).at("token").as_string() });
}

Reply issue_link_code(Visit& visit) {
	const Json made = visit.send("POST", "/api/line/relay/link-code", Json::object());
	return show_issued(visit, { .link_code = made.at("code").as_string(), .link_until = made.at("expires_at") });
}

Reply clear_relay_token(Visit& visit) {
	visit.send("DELETE", "/api/line/relay/token");
	return visit.go(kPath, "中継のトークンを消しました");
}

}

void add_home_settings_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path, save_presence);
	screens.act(path + "/rules/save", save_rule);
	screens.act(path + "/rules/remove", remove_rule);
	screens.act(path + "/rules/test", test_rule);
	screens.act(path + "/line", save_line);
	screens.act(path + "/line/clear", clear_line);
	screens.act(path + "/line/test", test_line);
	screens.act(path + "/relay/token", issue_relay_token);
	screens.act(path + "/relay/code", issue_link_code);
	screens.act(path + "/relay/clear", clear_relay_token);
}

}
