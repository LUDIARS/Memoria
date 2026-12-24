// Domain: web-frontend
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/rss/news_page.hpp"
#include "ui/rss/screens.hpp"

namespace memoria::server::ui::rss_screen {

using portus::Json;
using portus::Reply;

namespace {

Html switch_field(const Json& settings, std::string_view name, std::string_view label) {
	return html(R"(<label class="check"><input type="checkbox" name="{}" value="1" {}> {}</label>)", name, checked(settings.at(name).as_bool()), label);
}

Reply show(Visit& visit) {
	const Json settings = visit.get("/api/rss/settings");
	return show_view(visit, "settings", html(R"(<section class="panel"><h3>ニュースの設定</h3><form method="post" action="{}">{}{}{}{}
<div class="toolbar"><label>取得の間隔 <input class="short" type="number" name="poll_interval_minutes" min="5" max="1440" value="{}" required> 分</label><label>通知する点数 <input class="short" type="number" name="min_score_notify" min="0" max="1" step="0.05" value="{}" required> (0〜1)</label></div>
<div class="actions"><button data-while="保存中…">保存</button></div></form></section>
<section class="panel"><h3>Discord</h3><p class="muted">「今日のダイジェスト」と「気になるニュース (トレンドの検知)」を Discord の #news に投稿します。Bot がつながっていれば、毎朝 8 時に自動で投稿します。</p>
<form class="inline" method="post" action="{}">{}<button class="ghost" data-while="投稿中…">📨 Discord に今すぐ投稿</button></form></section>)",
		Link(view_address("settings")), switch_field(settings, "enabled", "決まった間隔で取りに行く"), switch_field(settings, "auto_score", "新しい記事を自動で AI が採点する"),
		switch_field(settings, "auto_summarize", "点の高い新しい記事を自動で AI が要約する (費用が増えます)"), switch_field(settings, "notify_enabled", "点の高い記事を通知する"),
		plain(settings.at("poll_interval_minutes")), plain(settings.at("min_score_notify")), Link(view_address("settings/discord")), confirm_field("Discord の #news に、今のダイジェストを投稿しますか？")));
}

Reply save(Visit& visit) {
	const Form& form = visit.form();
	Json changes = Json::object();
	for (const char* const name : { "enabled", "auto_score", "auto_summarize", "notify_enabled" }) changes.set(name, form.has(name));
	for (const char* const name : { "poll_interval_minutes", "min_score_notify" }) {
		const std::optional<double> value = form.number(name);
		if (!value) throw std::invalid_argument("取得の間隔と通知する点数を、数で入力してください");
		changes.set(name, *value);
	}
	visit.send("PATCH", "/api/rss/settings", changes);
	return visit.go(view_address("settings"), "保存しました");
}

Reply post_to_discord(Visit& visit) {
	const Json posted = visit.send("POST", "/api/rss/discord-post", Json::object());
	const auto mark = [&](const char* name) { return posted.at(name).as_bool() ? "○" : "×"; };
	return visit.go(view_address("settings"), std::string("Discord に投稿しました (ダイジェスト ") + mark("digestPosted") + " / トレンド " + mark("trendingPosted") + ")");
}

}

void add_settings_screens(Screens& screens) {
	const std::string path = view_address("settings");
	screens.show(path, show);
	screens.act(path, save);
	screens.act(path + "/discord", post_to_discord);
}

}
