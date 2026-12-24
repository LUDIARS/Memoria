// Domain: web-frontend
#include "ui/settings/connection_screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "http/reply.hpp"
#include "ui/settings/connection_views.hpp"
#include "ui/settings/maps_key_form.hpp"

namespace memoria::server::ui {

using connection_screen::kPath;
using portus::Json;
using portus::Reply;

namespace {

constexpr int kBadRequest = 400;
constexpr double kMaxDecimateMeters = 1000;

//押した結果のうち、その応答の中だけに出すもの
struct JustNow {
	Json github_check = {};
	std::string personality_token = {};
};

Reply show_all(const Visit& visit, const JustNow& now) {
	namespace view = connection_screen;
	Html body = view::openai_panel(visit.get("/api/llm/config").at("config"));
	body += view::github_panel(visit.get("/api/diary/settings"), now.github_check);
	body += maps_key_panel(visit);
	body += view::track_drawing_panel(visit.get("/api/tracks/settings"));
	body += view::steam_panel(visit.get("/api/activity/settings"));
	body += view::personality_panel(visit.get("/api/personality-export/status"), now.personality_token);
	return visit.show({ .tab = "settings", .sub = "api", .body = body, .styles = { "settings.css" } });
}

Reply show(Visit& visit) {
	return show_all(visit, {});
}

Reply save_openai(Visit& visit) {
	Json body = Json::object({ { "openai_model", visit.form().trimmed("openai_model") } });
	if (const std::string key = visit.form().trimmed("openai_api_key"); !key.empty()) body.set("openai_api_key", key);
	visit.send("PATCH", "/api/llm/config", body);
	return visit.go(kPath, "OpenAI の設定を保存しました");
}

Reply save_github(Visit& visit) {
	visit.send("POST", "/api/diary/settings", Json::object({ { "github_user", visit.form().trimmed("github_user") }, { "github_token", visit.form().trimmed("github_token") } }));
	return visit.go(kPath, "GitHub の設定を保存しました");
}

Reply check_github(Visit& visit) {
	return show_all(visit, { .github_check = visit.send("POST", "/api/diary/test-github") });
}

Reply save_track_drawing(Visit& visit) {
	Json body = Json::object({ { "show_polyline", visit.form().has("show_polyline") } });
	if (const auto meters = visit.form().number("decimate_meters")) {
		if (*meters < 0 || *meters > kMaxDecimateMeters) throw Refused(kBadRequest, "間引く距離は 0〜1000 で入れてください");
		body.set("decimate_meters", *meters);
	}
	visit.send("PATCH", "/api/tracks/settings", body);
	return visit.go(kPath, "軌跡の描き方を保存しました");
}

Reply save_steam(Visit& visit) {
	Json body = Json::object({ { "steam_id", visit.form().trimmed("steam_id") } });
	if (const std::string key = visit.form().trimmed("steam_api_key"); !key.empty()) body.set("steam_api_key", key);
	visit.send("PATCH", "/api/activity/settings", body);
	return visit.go(kPath, "Steam の設定を保存しました");
}

Reply switch_personality(Visit& visit) {
	const bool is_on = visit.form().has("enabled") && !visit.form().text("enabled").empty();
	visit.send("PATCH", "/api/personality-export/settings", Json::object({ { "enabled", is_on } }));
	return visit.go(kPath, is_on ? "性格の傾向を渡せるようにしました" : "性格の傾向を渡すのをやめました");
}

//トークンの全体は、この応答の中だけに出す
Reply issue_personality_token(Visit& visit) {
	const Json made = visit.send("POST", "/api/personality-export/token");
	Reply reply = show_all(visit, { .personality_token = made.at("token").as_string() });
	http::set_header(reply, "cache-control", "no-store");
	return reply;
}

Reply revoke_personality_token(Visit& visit) {
	visit.send("DELETE", "/api/personality-export/token");
	return visit.go(kPath, "トークンを失効させました");
}

}

void add_connection_settings_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/openai", save_openai);
	screens.act(path + "/github", save_github);
	screens.act(path + "/github/check", check_github);
	screens.act(path + "/tracks", save_track_drawing);
	screens.act(path + "/steam", save_steam);
	screens.act(path + "/personality", switch_personality);
	screens.act(path + "/personality/token", issue_personality_token);
	screens.act(path + "/personality/revoke", revoke_personality_token);
	add_maps_key_screens(screens);
}

}
