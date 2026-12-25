// Domain: web-frontend
#include "ui/bookmarks/detail_view.hpp"

#include <optional>
#include <string_view>

#include "ui/address.hpp"
#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"
#include "ui/words/word_list.hpp"

namespace memoria::server::ui::bookmark_screen {

using portus::Json;

namespace {

constexpr std::string_view kWaitingRefresh = "4";

std::string joined(const Json& names) {
	std::string out;
	for (const Json& name : names.items()) out += (out.empty() ? "" : ", ") + plain(name);
	return out;
}

std::string status_text(const Json& bookmark) {
	const std::string& status = bookmark.at("status").as_string();
	const std::string& error = bookmark.at("error").as_string();
	const std::string label = status == "pending" ? "要約中" : status == "error" ? "要約失敗" : bookmark.at("summary").as_string().empty() ? "要約なし" : "済み";
	return error.empty() ? label : label + " (" + error + ")";
}

//作り直しを待つ間も、書きかけのメモを消さないよう、ここだけを取り直す
Html summary_part(const Visit& visit, const Json& bookmark) {
	const Following making = follow(visit, bookmark.at("status") == Json("pending"), "bookmark-summary", plain(bookmark.at("id")), kWaitingRefresh);
	const std::string& summary = bookmark.at("summary").as_string();
	return html(R"(<section id="bookmark-summary" data-refresh="{}" data-chain="{}"><dl class="facts"><dt>追加</dt><dd>{}</dd><dt>最終アクセス</dt><dd>{}</dd><dt>アクセス回数</dt><dd>{}</dd><dt>状態</dt><dd>{}</dd></dl>
<h3>要約</h3><p class="written">{}</p></section>)",
		making.seconds, making.chains, date_time(bookmark.at("created_at")), date_time(bookmark.at("last_accessed_at")), plain(bookmark.at("access_count")), status_text(bookmark),
		summary.empty() ? "(要約なし)" : summary);
}

Html cloud_words(const Visit& visit, const Json& cloud, const std::string& title) {
	const std::string& status = cloud.at("status").as_string();
	if (status.empty()) return empty_note("まだありません。「生成」を押すと、この記事から AI が語を抜き出します。");
	if (status == "pending") return html(R"(<p class="pulse muted">抽出中…</p>)");
	if (status == "error") return html(R"(<p class="failure">失敗: {}</p>)", cloud.at("error").as_string());
	Json kept = Json::array();
	for (const Json& word : cloud.at("result").at("words").items()) {
		if (word.at("kept").as_bool()) kept.push_back(word);
	}
	return word_list(visit, kept, title);
}

//作りかけのものは、番地の cloud で追う (ブックマークの API は、でき上がったものだけを返す)
Html cloud_part(const Visit& visit, const Json& bookmark, const std::string& base) {
	const std::string asked = visit.query("cloud");
	const std::optional<Json> making = asked.empty() ? std::nullopt : visit.find("/api/wordcloud/" + path_part(asked));
	const bool is_own = making && making->at("origin_bookmark_id") == bookmark.at("id");
	const Json& cloud = is_own ? *making : bookmark.at("wordcloud");
	const Following waiting = follow(visit, cloud.at("status") == Json("pending"), "bookmark-word-cloud", asked, kWaitingRefresh);
	return html(R"(<section id="bookmark-cloud" data-refresh="{}" data-chain="{}"><h3>ワードクラウド {}</h3>{}</section>)",
		waiting.seconds, waiting.chains,
		action_button({ .action = base + "/cloud", .label = "生成", .style = "ghost small", .part = "bookmark-cloud" }), cloud_words(visit, cloud, bookmark.at("title").as_string()));
}

Html edit_form(const Json& bookmark, const std::string& base, const std::string& id) {
	return html(R"(<form class="foundation-form" method="post" action="{}" data-part="bookmark-{}? bookmark-categories detail">
<h3>カテゴリ</h3><input type="text" name="categories" value="{}" placeholder="カンマ区切り" aria-label="カテゴリ">
<h3>メモ</h3><textarea name="memo" rows="6" placeholder="メモを書く" aria-label="メモ">
{}</textarea><div class="actions"><button data-while="保存中…">保存</button></div></form>)", Link(base + "/save"), id, joined(bookmark.at("categories")), bookmark.at("memo").as_string());
}

Html other_actions(const Json& bookmark, const std::string& base, const std::string& id) {
	const bool has_page = !bookmark.at("html_path").as_string().empty();
	const std::string card = "bookmark-" + id;
	const Html page_actions = !has_page ? Html() : html(R"({}<a class="button ghost" href="/api/bookmarks/{}/html" target="_blank" rel="noopener">保存したページを開く</a>)",
		action_button({ .action = base + "/tabula", .label = "📄 Tabulaに登録", .part = "bookmark-note" }), id);
	return html(R"(<div class="actions">{}{}{}</div>)",
		action_button({ .action = base + "/resummarize", .label = "再要約", .part = card + "? bookmark-summary" }), page_actions,
		action_button({ .action = base + "/delete", .label = "削除", .style = "danger", .question = "このブックマークを削除しますか？", .part = card + " bookmark-categories detail" }));
}

Html access_part(const Visit& visit, const std::string& id) {
	Html items;
	const Json accesses = visit.get("/api/bookmarks/" + path_part(id) + "/accesses");
	for (const Json& access : accesses.at("items").items()) items += html(R"(<li>{}</li>)", date_time(access.at("accessed_at")));
	return html(R"(<h3>アクセス履歴</h3><ul class="accesses">{}</ul>)", items);
}

}

Html detail_view(const Visit& visit, const ListPlace& place, const Html& note) {
	if (place.opened.empty()) return {};
	const std::optional<Json> bookmark = visit.find("/api/bookmarks/" + path_part(place.opened));
	if (!bookmark) return {};
	const std::string id = plain(bookmark->at("id"));
	const std::string base = std::string(kPath) + "/" + id;
	const std::string& url = bookmark->at("url").as_string();
	return detail_panel(bookmark->at("title").as_string(), place.with_opened("").address(), html(R"(<p class="url">{}</p>{}{}{}{}<div id="bookmark-note">{}</div>{})",
		outside_link(url, url), summary_part(visit, *bookmark), cloud_part(visit, *bookmark, base), edit_form(*bookmark, base, id), other_actions(*bookmark, base, id), note, access_part(visit, id)));
}

}
