// Domain: web-frontend
#include "ui/frame.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "http/reply.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/notice.hpp"
#include "ui/tab_list.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

//定期の差し替え (ui.js) が付ける。通知を、読まれないまま消さないために見分ける
constexpr const char* kRefreshHeader = "x-memoria-refresh";

//画面に入れた文字がスクリプトになる道を、書き方 (markup) とは別にもう 1 つ塞ぐ
constexpr const char* kPolicy =
	"default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data: blob: https: http:; "
	"object-src 'none'; base-uri 'none'; form-action 'self'; frame-ancestors 'self'";
//Google の地図の決まりに合わせた分だけ広げる (developers.google.com/maps/documentation/javascript/content-security-policy)。
//画面に入った文字が動く 'unsafe-inline' のスクリプトは、ここでも許さない
constexpr const char* kGoogleMapsPolicy =
	"default-src 'self'; script-src 'self' 'unsafe-eval' https://*.googleapis.com https://*.gstatic.com https://*.google.com https://*.ggpht.com https://*.googleusercontent.com blob:; "
	"style-src 'self' 'unsafe-inline' https://fonts.googleapis.com; font-src 'self' https://fonts.gstatic.com; img-src 'self' data: blob: https: http:; "
	"connect-src 'self' https://*.googleapis.com https://*.google.com https://*.gstatic.com data: blob:; frame-src 'self' https://*.google.com; worker-src 'self' blob:; "
	"object-src 'none'; base-uri 'none'; form-action 'self'; frame-ancestors 'self'";

//どの画面にも効く設定
struct Choices {
	bool has_meals = true;				//「表示する」を切ったタブは出さない
	bool has_tracks = true;
	bool checks_in_by_position = true;	//開いている間、作業場所にいるかを確かめる
};

Choices read_choices(const Visit& visit) {
	const Json settings = visit.get("/api/privacy/settings").at("settings");
	return { settings.at("meals_visible").as_bool(true), settings.at("tracks_visible").as_bool(true), settings.at("workplace_geo_enabled").as_bool(true) };
}

Html tab_bar(const Page& page, const Choices& choices) {
	Html items;
	for (const Tab& tab : tabs()) {
		if (!tab.is_in_bar || (tab.id == "meals" && !choices.has_meals)) continue;
		items += html(R"(<a class="{}" href="{}" data-tab="{}"><span class="wide">{}</span><span class="narrow">{}</span></a>)",
			tab.id == page.tab ? "tab active" : "tab", Link(home_of(tab)), tab.id, tab.label, tab.short_label);
	}
	return html(R"(<nav class="tabs" id="tabs" aria-label="機能"><div class="tabs-scroll">{}</div>
<details class="tab-more" hidden><summary aria-label="ほかの機能">⋯</summary><div class="tab-more-menu"></div></details></nav>
<script src="/ui/assets/nav.js"></script>)", items);
}

Html sub_tab_bar(const Visit& visit, const Page& page, const Tab& tab, const Choices& choices) {
	if (tab.subs.empty()) return {};
	//ログは、中のタブを移っても同じ日を見る
	const std::string asked = tab.id == "worklog" ? visit.query("date") : "";
	const std::string day = !asked.empty() && shifted_day(asked, 0) == asked ? asked : "";
	Html items;
	for (const SubTab& sub : tab.subs) {
		if (tab.id == "worklog" && sub.id == "tracks" && !choices.has_tracks) continue;
		const std::string home = "/ui/" + std::string(tab.id) + "/" + std::string(sub.id);
		items += html(R"(<a class="{}" href="{}">{}</a>)", sub.id == page.sub ? "sub-tab active" : "sub-tab", Link(address(home, { { "date", day } })), sub.label);
	}
	return html(R"(<nav class="sub-tabs">{}</nav>)", items);
}

Html help_drawer(const Html& text) {
	if (text.empty()) return {};
	return html(R"(<details class="help"><summary class="button ghost">💡 ヘルプ</summary><div class="help-drawer">{}</div></details>)", text);
}

Html styles(const Page& page) {
	Html out;
	for (const std::string_view name : page.styles) out += html(R"(<link rel="stylesheet" href="/ui/assets/{}">)", name);
	return out;
}

Html scripts(const Page& page, const Choices& choices) {
	Html out = html(R"(<script type="module" src="/ui/assets/first-visit.js"></script>)");
	if (choices.checks_in_by_position) out += html(R"(<script type="module" src="/ui/assets/checkin.js"></script>)");
	for (const std::string_view name : page.scripts) out += html(R"(<script type="module" src="/ui/assets/{}"></script>)", name);
	return out;
}

std::string title_of(const Page& page, const Tab* tab) {
	if (!page.title.empty()) return page.title;
	if (!tab) return "Memoria";
	for (const SubTab& sub : tab->subs) {
		if (sub.id == page.sub) return std::string(sub.label);
	}
	return std::string(tab->label);
}

//referrer は見出しの no-referrer を画面の中だけ緩める。no-referrer のままだと、ブラウザがフォームの Origin を "null" にして送り、同じ画面からの要求と分からなくなる
Html head(const Page& page, const Tab* tab, const Choices& choices) {
	return html(R"(<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="referrer" content="same-origin">
<meta name="theme-color" content="#2a6df4">
<meta name="color-scheme" content="light dark">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-title" content="Memoria">
<title>{} — Memoria</title>
<link rel="icon" type="image/svg+xml" href="/favicon.svg">
<link rel="apple-touch-icon" href="/apple-touch-icon.png">
<link rel="manifest" href="/manifest.webmanifest">
<link rel="stylesheet" href="/ui/assets/base.css">
<link rel="stylesheet" href="/ui/assets/frame.css">
<link rel="stylesheet" href="/ui/assets/parts.css">
{}<script type="module" src="/ui/assets/page-errors.js"></script>
<script type="module" src="/ui/assets/ui.js"></script>
<script type="module" src="/ui/assets/pwa.js"></script>
{}</head>)", title_of(page, tab), styles(page), scripts(page, choices));
}

}

Html activity_badge(const Visit& visit) {
	std::size_t jobs = 0;
	const Json queues = visit.get("/api/queue/items");
	for (const auto& [name, queue] : queues.members()) jobs += queue.at("items").items().size();
	return html(R"(<a id="activity" class="activity" href="/ui/queue" title="作業中のジョブの数" data-refresh="10" data-from="/ui/parts/activity" {}>作業中 <b>{}</b></a>)",
		hidden(jobs == 0), jobs);
}

Reply framed(const Visit& visit, const Page& page) {
	const Tab* const tab = find_tab(page.tab);
	const Choices choices = read_choices(visit);
	const bool is_refresh = visit.request().headers.find(kRefreshHeader) != nullptr;
	const std::optional<Notice> notice = is_refresh ? std::nullopt : read_notice(visit.request());

	const Html top = html(R"(<header class="topbar"><a class="brand" href="/ui/">Memoria</a>{}
<div class="topbar-controls">{}<a class="button ghost" href="/ui/settings">⚙ 設定</a></div></header>)", activity_badge(visit), help_drawer(page.help));
	const Html middle = html(R"(<div class="layout"><main id="screen" class="screen">{}{}</main><aside id="detail" class="detail" {}>{}</aside></div>)",
		tab ? sub_tab_bar(visit, page, *tab, choices) : Html(), page.body, hidden(page.detail.empty()), page.detail);
	const Html whole = html(R"(<!doctype html><html lang="ja">{}<body>
{}
{}
{}
<div id="popup" class="popup" {}>{}</div>
{}
</body></html>)", head(page, tab, choices), top, tab_bar(page, choices), middle, hidden(page.popup.empty()), page.popup, notice_area(notice));

	Reply reply(page.status, whole.str());
	http::set_header(reply, "content-type", "text/html; charset=utf-8");
	http::set_header(reply, "content-security-policy", page.outside == Outside::google_maps ? kGoogleMapsPolicy : kPolicy);
	if (notice) http::set_header(reply, "set-cookie", expired_notice_cookie());
	return reply;
}

}
