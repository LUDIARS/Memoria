// Domain: web-frontend
#include "ui/notes/screens.hpp"

#include <string>

#include <portus/json.hpp>

#include "http/reply.hpp"
#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

constexpr const char* kPath = "/ui/notes";

//よその人の書いた HTML なので、スクリプト・通信・送信が動かないようにする
constexpr const char* kArticlePolicy =
	"sandbox; default-src 'none'; style-src 'unsafe-inline'; img-src data:; form-action 'none'; base-uri 'none'; frame-ancestors 'self'";

Html help() {
	return html(R"(<h3>📓 ノート</h3><h4>このタブで何ができるか</h4>
<p>自由に書けるノートエディタです。 テキスト / 見出し / リスト / 表 / 図 / 計算式が書けます。</p>
<h4>使い方</h4><ul><li>「+ 新規」 でノートを作成、 タイトルを付ける</li><li>本文で <code>/</code> キーを押すとブロック選択メニューが出る</li>
<li>ブックマークをノートに埋め込んで、 横にメモを書ける</li><li>ノート同士は <code>[[ノートの名前]]</code> でリンクできる</li></ul>)");
}

//Tabula へつながるまで時間が掛かることがあるので、中身はあとから読み込む
Reply show(Visit& visit) {
	const std::string content = address("/ui/notes/content", { { "q", visit.query("q") }, { "offset", visit.query("offset") } });
	return visit.show({
		.tab = "notes", .body = html(R"(<div id="notes" data-load="{}"><p class="pulse muted">メモに接続しています…</p></div>)", content),
		.styles = { "notes.css" }, .help = help(),
	});
}

//前の画面と同じく、手元の Tabula が返事をすることを確かめてから開く
Html editor(const Visit& visit) {
	(void)visit.get("/tabula/api/session?workspace=local");
	return html(R"(<div id="notes"><iframe class="note-editor" src="/tabula/?embedded=memoria" title="ノート"></iframe></div>)");
}

Html article(const Json& page, const std::string& place) {
	const std::string id = path_part(page.at("id").as_string());
	return html(R"(<li><details class="article"><summary>{}</summary><iframe class="note-text" src="/ui/notes/{}/text" title="{}" sandbox="" loading="lazy"></iframe></details>
<p class="muted">{} · {} · {}</p></li>)", page.at("title").as_string(), page.at("id").as_string(), page.at("title").as_string(), page.at("ownerName").as_string(), date_time(page.at("updatedAt")),
		outside_link(place + "#page=" + id, "Tabulaで編集"));
}

Html articles(const Visit& visit, const std::string& place) {
	const std::string search = visit.query("q");
	const Json page = visit.get(address("/api/tabula/pages", { { "q", search }, { "offset", visit.query("offset") } }));
	Html items;
	for (const Json& item : page.at("items").items()) items += article(item, place);
	const Json& next = page.at("nextOffset");
	const Html more = !next.is_number() ? Html() : html(R"(<a class="button ghost" href="{}">次の記事</a>)", Link(address(kPath, { { "q", search }, { "offset", plain(next) } })));
	return html(R"(<div id="notes"><form class="toolbar" method="get" action="/ui/notes"><input type="search" name="q" value="{}" placeholder="共有ワークスペースの記事を探す" aria-label="検索"><button class="ghost">検索</button></form>
{}<ul class="rows">{}</ul><div class="more-bar">{}</div></div>)", search, items.empty() ? empty_note("共有記事はありません") : Html(), items, more);
}

Reply show_content(Visit& visit) {
	const Json place = visit.get("/api/tabula");
	const bool is_local = place.at("mode") == Json("local");
	return visit.show({ .tab = "notes", .body = is_local ? editor(visit) : articles(visit, place.at("url").as_string()), .styles = { "notes.css" } });
}

Reply show_text(Visit& visit) {
	const Json page = visit.get("/api/tabula/pages/" + path_part(visit.variable("id")));
	Reply reply(200, "<!doctype html><meta charset=\"utf-8\"><style>body{font:16px sans-serif;overflow-wrap:anywhere;background:#fff;color:#1d2230}</style>" + page.at("document").at("html").as_string());
	http::set_header(reply, "content-type", "text/html; charset=utf-8");
	http::set_header(reply, "content-security-policy", kArticlePolicy);
	return reply;
}

}

void add_note_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.show("/ui/notes/content", show_content);
	screens.show("/ui/notes/{id}/text", show_text);
}

}
