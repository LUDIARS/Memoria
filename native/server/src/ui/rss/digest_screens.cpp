// Domain: web-frontend
#include <string>

#include <portus/json.hpp>

#include "ui/format.hpp"
#include "ui/markdown.hpp"
#include "ui/parts.hpp"
#include "ui/rss/news_page.hpp"
#include "ui/rss/screens.hpp"

namespace memoria::server::ui::rss_screen {

using portus::Json;
using portus::Reply;

namespace {

Reply show(Visit& visit) {
	const Json digest = visit.get("/api/rss/digest").at("digest");
	const bool has_digest = !digest.is_null();
	return show_view(visit, "", html(R"(<div class="toolbar"><h2>今日のダイジェスト</h2><span class="muted">{}</span><span class="grow"></span><form class="inline" method="post" action="{}"><button class="{}" data-while="書いています… 少し時間がかかります">{}</button></form></div>{})",
		has_digest ? calendar_day(digest.at("date").as_string()) : "", Link(view_address("digest")), has_digest ? "ghost" : "", has_digest ? "↻ 作り直す" : "✨ ダイジェストを作る",
		has_digest ? html(R"(<div class="panel written">{}</div>)", markdown(digest.at("content").as_string())) : empty_note("まだダイジェストがありません。上のボタンで、最近の上位の記事から「今日のまとめ」を作れます。")));
}

Reply make(Visit& visit) {
	visit.send("POST", "/api/rss/digest", Json::object());
	return visit.go(kPath, "ダイジェストを作りました");
}

}

void add_digest_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.act(view_address("digest"), make);
}

}
