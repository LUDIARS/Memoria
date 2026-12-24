// Domain: web-frontend
//興味テーマ: AI が記事を採点するときの好み
#include <stdexcept>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"
#include "ui/rss/news_page.hpp"
#include "ui/rss/screens.hpp"

namespace memoria::server::ui::rss_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr double kDefaultWeight = 1;

Html interest_row(const Json& interest) {
	const std::string id = plain(interest.at("id"));
	const std::string part = "interest-" + id;
	const std::string action = std::string(kPath) + "/interests/" + id;
	const bool is_enabled = interest.at("enabled").as_number() != 0;
	const std::string& label = interest.at("label").as_string();
	return html(R"(<li id="{}"><div class="toolbar"><span><strong>🎯 {}</strong> <span class="muted">×{}</span> {}</span><span class="grow"></span>{}{}</div><p class="muted">{}</p></li>)",
		part, label, plain(interest.at("weight")), is_enabled ? Html() : badge("休み", "busy"),
		action_button({ .action = action + "/enable", .label = is_enabled ? "休む" : "また使う", .style = "ghost small", .fields = { { "enabled", is_enabled ? "0" : "1" } }, .part = part }),
		action_button({ .action = action + "/delete", .label = "削除", .style = "danger small", .question = "興味テーマ「" + label + "」を削除しますか？", .part = "screen" }), interest.at("prompt").as_string());
}

Reply show(Visit& visit) {
	const Json interests = visit.get("/api/rss/interests").at("items");
	Html rows;
	for (const Json& interest : interests.items()) rows += interest_row(interest);
	return show_view(visit, "interests", html(R"(<section class="panel"><h3>興味テーマを追加</h3><p class="muted">見たい記事を言葉で書いておくと、AI がそれに合わせて新しい記事を採点します。</p>
<form class="foundation-form" method="post" action="{}" data-part="screen"><label class="field">テーマの名前<input type="text" name="label" maxlength="80" placeholder="例: 生成AIのビジネス活用" required></label>
<label class="field">どんな記事を見たいか<textarea name="prompt" maxlength="1000" placeholder="例: 企業の生成AI導入の事例・規制・新製品。ポエムや求人は要らない" required></textarea></label>
<label class="field short">重み (0〜2)<input type="number" name="weight" min="0" max="2" step="0.1" value="1"></label><div class="actions"><button data-while="追加中…">+ 追加</button></div></form></section>
<div class="toolbar"><h3>登録済みのテーマ ({})</h3><span class="grow"></span>{}</div>{}<ul class="rows">{}</ul>)",
		Link(view_address("interests/add")), interests.items().size(), action_button({ .action = view_address("interests/rescore"), .label = "↻ 全部の記事を採点し直す", .question = "全部の記事の採点を消して、裏で採点し直しますか？", .part = "screen" }),
		rows.empty() ? empty_note("興味テーマがまだありません。追加すると、AI が記事をあなたの好みで採点します。") : Html(), rows));
}

std::string api_of(const Visit& visit) {
	return "/api/rss/interests/" + path_part(visit.variable("id"));
}

Reply add(Visit& visit) {
	const Form& form = visit.form();
	const std::string label = form.trimmed("label");
	const std::string prompt = form.trimmed("prompt");
	if (label.empty() || prompt.empty()) throw std::invalid_argument("テーマの名前と、どんな記事を見たいかを入力してください");
	visit.send("POST", "/api/rss/interests", Json::object({ { "label", label }, { "prompt", prompt }, { "weight", form.number("weight").value_or(kDefaultWeight) } }));
	return visit.go(view_address("interests"), "追加しました");
}

Reply enable(Visit& visit) {
	visit.send("PATCH", api_of(visit), Json::object({ { "enabled", visit.form().text("enabled") == "1" } }));
	return visit.go(view_address("interests"));
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return visit.go(view_address("interests"), "削除しました");
}

Reply rescore(Visit& visit) {
	visit.send("POST", "/api/rss/rescore", Json::object());
	return visit.go(view_address("interests"), "裏で採点し直しています。終わったものから「ディスカバー」に並びます");
}

}

void add_interest_screens(Screens& screens) {
	const std::string path = view_address("interests");
	screens.show(path, show);
	screens.act(path + "/add", add);
	screens.act(path + "/rescore", rescore);
	screens.act(path + "/{id}/enable", enable);
	screens.act(path + "/{id}/delete", erase);
}

}
