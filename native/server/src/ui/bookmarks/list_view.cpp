// Domain: web-frontend
#include "ui/bookmarks/list_view.hpp"

#include <array>

#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::bookmark_screen {

using portus::Json;

namespace {

constexpr std::array kSorts = std::to_array<Choice>({
	{ "", "追加日 (新しい順)" }, { "created_asc", "追加日 (古い順)" }, { "accessed_desc", "最終アクセス (新しい順)" },
	{ "accessed_asc", "最終アクセス (古い順)" }, { "title_asc", "タイトル (A→Z)" },
});

//要約を待っている札だけを取り直す
constexpr std::string_view kPendingRefresh = "3";

Html search_form(const ListPlace& place) {
	return html(R"(<form class="toolbar" method="get" action="{}" data-auto data-part="bookmark-list bookmark-categories">{}
<select name="sort" aria-label="並び順">{}</select><input type="search" name="q" value="{}" placeholder="タイトル・URL・要約から検索" aria-label="検索"></form>)",
		Link(kPath), place.category.empty() ? Html() : hidden_field("category", place.category), choices(kSorts, place.sort), place.search);
}

Html add_form() {
	return html(R"(<form class="toolbar" method="post" action="/ui/database/bookmarks/add" data-part="bookmark-list">
<input type="url" name="url" placeholder="URL を貼り付けて追加…" aria-label="追加する URL" required><button data-while="取得中…">+ 追加</button></form>)");
}

Html category_item(const ListPlace& place, const std::string& name, std::string_view label, double count) {
	return html(R"(<li><a class="{}" href="{}">{}<span class="count">{}</span></a></li>)",
		place.category == name ? "active" : "", Link(place.with_category(name).with_opened("").address()), label, grouped(count));
}

Html category_side(const Visit& visit, const ListPlace& place) {
	const double all = visit.get("/api/bookmarks?limit=1").at("total").as_number();
	Html items = category_item(place, "", "すべて", all);
	const Json categories = visit.get("/api/categories");
	for (const Json& item : categories.at("items").items()) {
		const std::string& name = item.at("category").as_string();
		items += category_item(place, name, name, item.at("count").as_number());
	}
	return html(R"(<details id="bookmark-categories" class="side" open><summary>カテゴリ</summary><ul class="side-list">{}</ul></details>)", items);
}

Html status_badge(const Json& bookmark) {
	const std::string& status = bookmark.at("status").as_string();
	if (status == "pending") return badge("要約中", "busy");
	if (status == "error") return badge("要約失敗", "bad");
	return {};
}

Html card(const Visit& visit, const ListPlace& place, const Json& bookmark) {
	const std::string id = plain(bookmark.at("id"));
	const Following summary = follow(visit, bookmark.at("status") == Json("pending"), "bookmark-summary", id, kPendingRefresh);
	Html categories;
	for (const Json& name : bookmark.at("categories").items()) categories += badge(plain(name), "");
	return html(R"(<article id="bookmark-{}" class="card" data-refresh="{}" data-chain="{}">
<input class="pick" type="checkbox" name="ids" value="{}" form="picked" aria-label="選ぶ">
<h3><a class="cover" href="{}" data-part="detail">{}</a></h3>
<div class="url">{}</div><p class="summary">{}</p><div class="labels">{}</div>
<div class="foot"><span>追加: {}</span><span>{} 回</span></div>
<div class="foot"><span>最終: {}</span><span>{}</span></div></article>)",
		id, summary.seconds, summary.chains, id, Link(place.with_opened(id).address()), bookmark.at("title").as_string(), bookmark.at("url").as_string(), bookmark.at("summary").as_string(), categories,
		date_time(bookmark.at("created_at")), plain(bookmark.at("access_count")), date_time(bookmark.at("last_accessed_at")), status_badge(bookmark));
}

Html cards(const Visit& visit, const ListPlace& place) {
	const Json page = visit.get(place.api_address());
	const auto& items = page.at("items").items();
	const auto total = static_cast<std::size_t>(page.at("total").as_number());
	Html out;
	for (const Json& bookmark : items) out += card(visit, place, bookmark);
	const std::size_t shown = place.offset + items.size();
	const Html nothing = total == 0 ? empty_note(place.search.empty() && place.category.empty() ? "ブックマークがありません。Chrome 拡張からページを保存してください。" : "当てはまるブックマークはありません。") : Html();
	return html(R"(<div id="bookmark-list" class="main">{}<div id="bookmark-cards" class="cards">{}</div>{}</div>)",
		nothing, out, more_bar({ .list = "bookmark-cards", .next = place.with_offset(shown).with_opened("").address(), .shown = shown, .total = total }));
}

//札のチェックは form="picked" でここに入る
Html picked_bar() {
	return html(R"(<form id="picked" class="picked" method="post" action="/ui/database/bookmarks/export" data-picked="ids" data-plain hidden>
<span><b>0</b> 件選択中</span><button>選んだものを書き出す</button><button class="ghost" type="reset">選択を外す</button></form>)");
}

Html transfer_box() {
	return html(R"(<details class="panel"><summary>📤 書き出し / 📥 取り込み</summary>
<p class="muted">ブックマークを JSON で書き出し、取り込みます。もうある URL は飛ばします。</p>
<div class="actions"><form class="inline" method="post" action="/ui/database/bookmarks/export" data-plain><button class="ghost">全部を書き出す</button></form>
<form class="toolbar" method="post" action="/ui/database/bookmarks/import" enctype="multipart/form-data"><input type="file" name="file" accept="application/json,.json" required><button data-while="取り込み中…">取り込む</button></form></div></details>)");
}

}

Html list_view(const Visit& visit, const ListPlace& place) {
	return html(R"({}{}{}<div class="with-side">{}{}</div>{})", search_form(place), add_form(), picked_bar(), category_side(visit, place), cards(visit, place), transfer_box());
}

}
