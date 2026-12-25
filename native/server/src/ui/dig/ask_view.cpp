// Domain: web-frontend
#include "ui/dig/ask_view.hpp"

#include <string>
#include <vector>

#include "js/text.hpp"
#include "ui/address.hpp"
#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::dig_screen {

using portus::Json;

namespace {

constexpr std::size_t kNamedUnits = 60;		//確かめの文に出す、問いの長さ
constexpr std::string_view kPendingRefresh = "4";
constexpr Flag kAutofocus{ "autofocus" };

Html theme_item(const DigPlace& place, const std::string& theme, const std::string& hint, const std::string& count) {
	return html(R"(<li><a class="{}" href="{}" data-part="{}" title="{}">{}<span class="count">{}</span></a></li>)",
		place.theme == theme ? "active" : "", Link(place.with_theme(theme).address()), kPlaceParts, hint, theme.empty() ? "全部" : theme, count);
}

//選んでいるテーマと、問いと一緒に送る値。テーマを変えたとき、書きかけの問いを残してここだけを差し替える
Html chosen_theme(const DigPlace& place) {
	const Html badge = place.theme.empty() ? Html() : html(R"(<p class="chosen">テーマ: <b>{}</b> <a class="button ghost small" href="{}" data-part="{}" title="テーマ選択を解除">×</a></p>)",
		place.theme, Link(place.with_theme("").address()), kPlaceParts);
	return html(R"(<div id="dig-theme">{}{}{}</div>)", hidden_field("theme", place.theme), hidden_field("cloud", place.cloud), badge);
}

Html engine_choices(const Visit& visit, const DigPlace& place) {
	const Json engines = visit.get("/api/dig/engines");
	std::vector<Choice> items;
	for (const Json& engine : engines.at("items").items()) items.push_back({ engine.at("key").as_string(), engine.at("label").as_string() });
	return choices(items, place.engine);
}

Html draft_hint(const std::string& word, const std::string& source, const std::string& theme, const DigPlace& place) {
	const std::string from = source.empty() ? "" : " (「" + js::slice_units(source, kNamedUnits) + "」から)";
	return html(R"(<p id="dig-hint" class="hint">💡 <b>{}</b> について何を知りたいですか？{} 書き足して、{}で掘り下げるなら「ディグる」、別のテーマで調べるなら「別テーマとして検索」を押してください。 <a href="{}" data-part="dig-hint">閉じる</a></p>)",
		word, from, theme.empty() ? "同じテーマ" : "テーマ「" + theme + "」の中", Link(place.address()));
}

std::string status_name(const std::string& status) {
	return status == "pending" ? "調査中" : status == "error" ? "失敗" : "";
}

Html history_item(const Visit& visit, const Json& session, const DigPlace& place) {
	const std::string id = plain(session.at("id"));
	const std::string& query = session.at("query").as_string();
	const std::string& theme = session.at("theme").as_string();
	const std::string& status = session.at("status").as_string();
	const Following research = follow(visit, status == "pending", "dig-session", id, kPendingRefresh);
	const std::string question = "このディグを削除しますか？\n「" + js::slice_units(query, kNamedUnits) + "」";
	return html(R"(<li id="dig-{}" class="{}" data-refresh="{}" data-chain="{}"><a class="query" href="{}" data-part="{}">{}</a>{}{}<span class="muted">{}</span>{}</li>)",
		id, place.opened == id ? "active" : "", research.seconds, research.chains, Link(place.with_opened(id).address()), kPlaceParts, query,
		status_name(status).empty() ? Html() : badge(status_name(status), status == "pending" ? "busy" : "bad"), theme.empty() || theme == place.theme ? Html() : badge(theme),
		date_time(session.at("created_at")), action_button({ .action = place.address("/" + id + "/delete"), .label = "×", .style = "ghost small", .question = question, .part = kPlaceParts }));
}

}

Html theme_side(const Visit& visit, const DigPlace& place) {
	const Json themes = visit.get("/api/dig/themes");
	Html items;
	for (const Json& theme : themes.at("items").items()) {
		items += theme_item(place, theme.at("theme").as_string(), theme.at("last_query").as_string() + "\n最終: " + date_time(theme.at("last_at")), grouped(theme.at("session_count").as_number()));
	}
	return html(R"(<details id="dig-themes" class="side" open><summary>テーマ</summary><ul class="side-list">{}{}</ul></details>)", theme_item(place, "", "", ""), items);
}

Html ask_form(const Visit& visit, const DigPlace& place, const Json& session) {
	const std::string word = visit.query("word");
	const std::string& own_theme = session.at("theme").as_string();
	const Html hint = word.empty() ? Html() : draft_hint(word, visit.query("source"), own_theme.empty() ? place.theme : own_theme, place);
	return html(R"(<form class="panel foundation-form dig-ask" method="post" action="{}"><h2>テーマを決めて深掘り</h2>
<p class="muted">掘りたい話題やキーワードを書いて「ディグる」を押すと、Web 検索と AI が関連する記事を集めて整理します。同じテーマで何度も掘ると、前に集めたキーワードと記事を引き継いで、まだ無いものを探します。</p>
{}{}<textarea id="dig-query" name="query" rows="5" required {} data-send-keys aria-label="調べたいこと" placeholder="例: WebGPU の compute shader で readback を効率化する方法は？ ベンチマークやベストプラクティスを集めたい">
{}</textarea><div class="actions"><button data-while="始めています…">🔎 ディグる</button><button class="ghost" name="fresh" value="1" title="いまのテーマを引き継がず、新しいテーマで調べる" data-while="始めています…">🌿 別テーマとして検索</button>
<label class="engine">検索エンジン <select name="engine">{}</select></label></div></form>)",
		Link(std::string(kPath) + "/start"), chosen_theme(place), hint, kAutofocus(!word.empty()), word.empty() ? "" : word + " について ", engine_choices(visit, place));
}

Html history_part(const Visit& visit, const Json& history, const DigPlace& place) {
	if (history.items().empty()) return html(R"(<section id="dig-history">{}</section>)", empty_note(place.theme.empty() ? "まだ何も調べていません" : "テーマ「" + place.theme + "」のディグはありません"));
	Html items;
	for (const Json& session : history.items()) items += history_item(visit, session, place);
	return html(R"(<section id="dig-history" class="panel dig-history"><h3>前のディグ ({} 件)</h3><ul>{}</ul></section>)", history.items().size(), items);
}

}
