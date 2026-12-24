// Domain: web-frontend
#include "ui/clever_search/screens.hpp"

#include <optional>
#include <stdexcept>
#include <string>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/clever_search/report_view.hpp"
#include "ui/format.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui {

using portus::Json;
using portus::Reply;

namespace {

using clever_search_screen::kPath;

Html help() {
	return html(R"(<h3>🔭 クレバーサーチ</h3><h4>このタブで何ができるか</h4>
<p>Memoria に蓄積した開発・会話・ブックマーク・調査・日記・タスクを、1 つの単語で横断検索します。検索内容は外部 AI へ送られません。</p>
<h4>レポートの見方</h4><ul><li>カテゴリごとの件数と期間から、どこに関連記録が多いかを確認</li><li>「代表の引用」で大量の結果を手早く眺める</li><li>「全引用を展開」で検索に一致した根拠をすべて確認</li></ul>
<h4>保存済みのレポート</h4><p>同じ単語のレポートは保存され、次回はすぐ表示されます。新しい記録を含めて作り直す場合だけ「保存済みのものを使わずに作り直す」を選びます。</p>)");
}

Html saved_reports(const Visit& visit, const std::string& opened) {
	const Json saved = visit.get("/api/clever-search/reports?limit=30");
	Html items;
	for (const Json& item : saved.at("items").items()) {
		const std::string id = plain(item.at("id"));
		items += html(R"(<li><a class="{}" href="{}" data-part="screen" title="{}">{}<span class="count">{} 件</span></a></li>)",
			id == opened ? "active" : "", Link(address(kPath, { { "report", id } })), date_time(item.at("createdAt")), item.at("query").as_string(), grouped(item.at("totalHits").as_number()));
	}
	return html(R"(<details class="side" open><summary>保存済みレポート</summary>{}</details>)", items.empty() ? html(R"(<p class="muted">まだありません</p>)") : html(R"(<ul class="side-list">{}</ul>)", items));
}

Html search_form(const std::string& query) {
	return html(R"(<form class="panel" method="post" action="{}" data-part="screen"><p class="muted">Memoria の中の開発・会話・知識・日記・タスクを、外の AI へ送らずに横断して探します。</p>
<div class="toolbar"><input class="grow" type="search" name="query" value="{}" maxlength="120" placeholder="探したい単語を入力" aria-label="探したい単語" autocomplete="off" required><button data-while="探しています…">レポート作成</button></div>
<label class="check"><input type="checkbox" name="refresh" value="1">保存済みのものを使わずに作り直す</label></form>)", Link(std::string(kPath) + "/search"), query);
}

Reply show(Visit& visit) {
	const std::string opened = visit.query("report");
	const std::optional<Json> answer = opened.empty() ? std::nullopt : visit.find("/api/clever-search/reports/" + path_part(opened));
	const Html result = answer ? clever_search_screen::report_view(visit, *answer) : opened.empty() ? Html() : empty_note("このレポートはもうありません。");
	return visit.show({
		.tab = "clever-search",
		.body = html(R"(<div class="with-side">{}<div class="main">{}{}</div></div>)", saved_reports(visit, opened), search_form(answer ? answer->at("report").at("query").as_string() : ""), result),
		.styles = { "clever-search.css" }, .help = help(),
	});
}

Reply search(Visit& visit) {
	const std::string query = visit.form().trimmed("query");
	if (query.empty()) throw std::invalid_argument("検索語を入力してください");
	const Json answer = visit.send("POST", "/api/clever-search", Json::object({ { "query", query }, { "refresh", visit.form().has("refresh") } }));
	return visit.go(address(kPath, { { "report", plain(answer.at("reportId")) } }), (answer.at("cached").as_bool() ? "保存済みのものを表示しました" : "レポートを作りました") + (" (" + plain(answer.at("retrievalElapsedMs")) + " ms)"));
}

}

void add_clever_search_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.act(std::string(kPath) + "/search", search);
}

}
