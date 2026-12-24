// Domain: web-frontend
#include "ui/tutorial/screens.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

#include <portus/json.hpp>

#include "http/reply.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"
#include "ui/settings/auto_flags.hpp"
#include "ui/tab_list.hpp"
#include "ui/tutorial/step_views.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;
using tutorial_screen::kPath;

namespace {

constexpr std::size_t kKeyStep = 5;
constexpr const char* kTitle = "はじめての Memoria";

Reply show_step(const Visit& visit, std::size_t step, const std::string& new_key = "") {
	Html body = tutorial_screen::step_bar(step);
	body += tutorial_screen::step_body(visit, step, new_key);
	body += tutorial_screen::step_buttons(step);
	return visit.show({ .title = kTitle, .body = html(R"(<div class="guide">{}</div>)", body), .styles = { "settings.css", "tutorial.css" }, .scripts = { "notices.js", "tutorial.js" } });
}

Reply show(Visit& visit) {
	return show_step(visit, std::clamp<std::size_t>(offset_of(visit.query("step")), 1, tutorial_screen::kStepCount));
}

//初めて開いた端末で、画面の上に出る誘い
Reply invite(Visit& visit) {
	return visit.show({ .title = kTitle, .popup = popup_box("🎓 はじめての Memoria", "/ui/", html(R"(<p>はじめに決めておくことと、できることを、6 枚で案内します。</p>
<p class="muted">あとから見るときは、設定 → セットアップ手順 から開けます。</p><div class="actions"><a class="button" href="{}">案内を見る</a><a class="button ghost" href="/ui/" data-dismiss>あとで</a></div>)", Link(kPath))) });
}

Reply restart(Visit& visit) {
	visit.send("POST", "/api/tutorial/reset");
	return visit.go(kPath);
}

Reply finish(Visit& visit) {
	visit.send("POST", "/api/tutorial/complete");
	return visit.go(home_of(*find_tab(kFirstTab)), "設定 → セットアップ手順 から、いつでも見直せます");
}

Reply save_auto_flags(Visit& visit) {
	visit.send("PATCH", "/api/privacy/settings", auto_flag_patch(visit.form()));
	return visit.go(std::string(kPath) + "?step=2", "保存しました");
}

//合言葉の全体は、この応答の中だけに出す
Reply make_key(Visit& visit) {
	const Json made = visit.send("POST", "/api/locations/settings/regenerate");
	Reply reply = show_step(visit, kKeyStep, made.at("key").as_string());
	http::set_header(reply, "cache-control", "no-store");
	return reply;
}

}

void add_tutorial_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.show(path + "/invite", invite);
	screens.act(path + "/restart", restart);
	screens.act(path + "/finish", finish);
	screens.act(path + "/auto", save_auto_flags);
	screens.act(path + "/key", make_key);
}

}
