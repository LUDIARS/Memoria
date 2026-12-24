// Domain: web-frontend
#include "ui/dictionary/entry_views.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

#include <portus/json.hpp>

#include "js/text.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"
#include "ui/record_address.hpp"

namespace memoria::server::ui::dictionary_screen {

using portus::Json;

namespace {

constexpr std::size_t kPageSize = 60;
constexpr std::size_t kSnippetUnits = 320;

std::string place_address(const std::string& search, const std::string& opened, std::size_t offset = 0) {
	return address(kPath, { { "q", search }, { "offset", offset > 0 ? std::to_string(offset) : "" }, { "open", opened } });
}

Html card(const Json& entry, const std::string& search) {
	const std::string id = plain(entry.at("id"));
	const std::string& definition = entry.at("definition").as_string();
	const std::string& text = definition.empty() ? entry.at("notes").as_string() : definition;
	return html(R"(<article id="entry-{}" class="card"><h3><a class="cover" href="{}" data-part="detail">{}</a></h3><p class="summary">{}</p><div class="foot"><span>{} 件リンク</span><span>{}</span></div></article>)",
		id, Link(place_address(search, id)), entry.at("term").as_string(), js::slice_units(text, kSnippetUnits), plain(entry.at("link_count")), date_time(entry.at("updated_at")));
}

Html hidden_words_box(const Visit& visit) {
	const Json hidden = visit.get("/api/stopwords");
	const auto& words = hidden.at("items").items();
	if (words.empty()) return html(R"(<div id="hidden-words"></div>)");
	Html items;
	for (const Json& item : words) {
		const std::string& word = item.at("word").as_string();
		items += html(R"(<li>{} {}</li>)", word, action_button({ .action = std::string(kPath) + "/unhide", .label = "また出す", .style = "ghost small", .fields = { { "word", word } }, .part = "hidden-words" }));
	}
	return html(R"(<details id="hidden-words" class="panel"><summary>🗑 今後出さない語 ({})</summary><p class="muted">語の窓の「今後出さない」で決めた語です。ワードクラウドと関連ワードグラフに出しません。</p><ul class="chips">{}</ul></details>)", words.size(), items);
}

//つながっている記録の名前。もう無い記録は、種類と番号だけにする
struct Source {
	std::string label;
	std::string url;		//ブックマークの元のページ
};

Source source_of(const Visit& visit, const std::string& kind, const std::string& id) {
	const auto found = [&](const char* api) { return visit.find(api + path_part(id)); };
	if (kind == "cloud") {
		if (const std::optional<Json> cloud = found("/api/wordcloud/")) return { "🌐 雲: " + cloud->at("label").as_string(), "" };
	} else if (kind == "dig") {
		if (const std::optional<Json> session = found("/api/dig/")) return { "🔎 ディグ: " + session->at("query").as_string(), "" };
	} else if (kind == "bookmark") {
		if (const std::optional<Json> bookmark = found("/api/bookmarks/")) return { "📑 " + bookmark->at("title").as_string(), bookmark->at("url").as_string() };
	}
	return { "", "" };
}

Html links_part(const Visit& visit, const Json& entry, const std::string& base) {
	Html items;
	for (const Json& link : entry.at("links").items()) {
		const std::string& kind = link.at("source_kind").as_string();
		const std::string id = plain(link.at("source_id"));
		const Source source = source_of(visit, kind, id);
		const std::string screen = record_address(kind, id);
		const Html label = source.label.empty() || screen.empty() ? html(R"(<span class="muted">{} #{} (もうありません)</span>)", kind, id) : html(R"(<a href="{}">{}</a>)", Link(screen), source.label);
		items += html(R"(<li>{}{} {}</li>)", label, web_link(source.url) ? html(R"( {})", outside_link(source.url, "↗")) : Html(),
			action_button({ .action = base + "/unlink", .label = "×", .style = "ghost small", .question = "この記録とのつながりを外しますか？", .fields = { { "kind", kind }, { "source", id } }, .part = "entry-links" }));
	}
	return html(R"(<section id="entry-links"><h3>つながっている調査記録</h3>{}</section>)", items.empty() ? html(R"(<p class="muted">まだありません</p>)") : html(R"(<ul class="entry-links">{}</ul>)", items));
}

}

Html list_view(const Visit& visit) {
	const std::string search = visit.query("q");
	const Json found = visit.get(address("/api/dictionary", { { "q", search } }));
	const Slice slice = slice_of(found.at("items"), offset_of(visit.query("offset")), kPageSize);
	Html cards;
	for (const Json& entry : slice.items) cards += card(entry, search);
	const Html nothing = slice.total > 0 ? Html() : empty_note(search.empty() ? "辞書はまだ空です。ここで単語を足すほか、雲の語や、ディグの「📖 辞書に追加」からも登録できます。" : "当てはまる単語はありません。");
	return html(R"(<div class="bar"><form class="toolbar" method="get" action="{}" data-auto data-part="dict-list"><input type="search" name="q" value="{}" placeholder="単語・説明・メモで検索" aria-label="検索"></form>
<form class="toolbar" method="post" action="{}" data-part="screen detail"><input type="text" name="term" placeholder="新しい単語" aria-label="新しい単語" required><button>＋ 追加</button></form></div>
<div id="dict-list">{}<div id="dict-cards" class="cards">{}</div>{}</div>{})",
		Link(kPath), search, Link(std::string(kPath) + "/add"), nothing, cards, more_bar({ .list = "dict-cards", .next = place_address(search, "", slice.end), .shown = slice.end, .total = slice.total }), hidden_words_box(visit));
}

Html detail_view(const Visit& visit, const std::string& opened) {
	if (opened.empty()) return {};
	const std::optional<Json> entry = visit.find("/api/dictionary/" + path_part(opened));
	if (!entry) return {};
	const std::string id = plain(entry->at("id"));
	const std::string base = std::string(kPath) + "/" + id;
	const std::string& term = entry->at("term").as_string();
	const std::string question = "「" + term + "」を辞書から削除しますか？";
	return detail_panel(term, place_address(visit.query("q"), ""), html(R"(<form class="foundation-form" method="post" action="{}" data-part="entry-{}? detail"><label class="field">単語<input type="text" name="term" value="{}" required></label>
<label class="field">説明<textarea name="definition" rows="8" placeholder="調べた内容や定義。Markdown で書けます">
{}</textarea></label><label class="field">メモ<textarea name="notes" rows="4" placeholder="追加メモ">
{}</textarea></label><div class="actions"><button data-while="保存中…">保存</button></div></form>{}<div class="actions">{}</div>)",
		Link(base + "/save"), id, term, entry->at("definition").as_string(), entry->at("notes").as_string(), links_part(visit, *entry, base),
		action_button({ .action = base + "/delete", .label = "削除", .style = "danger", .question = question, .part = "dict-list detail" })));
}

}
