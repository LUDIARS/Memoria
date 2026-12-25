// Domain: web-frontend
#include "ui/dig/result_view.hpp"

#include <string>
#include <string_view>

#include "js/text.hpp"
#include "ui/dig/word_graph_view.hpp"
#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/markdown.hpp"
#include "ui/parts.hpp"
#include "ui/words/word_list.hpp"

namespace memoria::server::ui::dig_screen {

using portus::Json;

namespace {

constexpr std::string_view kPendingRefresh = "2";
constexpr std::size_t kNamedUnits = 60;

//検索結果のページと、AI の下見。どちらも { title, url, domain, snippet } の並び
Html found_pages(const Json& pages) {
	Html items;
	for (const Json& page : pages.items()) {
		const std::string& url = page.at("url").as_string();
		const std::string& title = page.at("title").as_string();
		const std::string& domain = page.at("domain").as_string();
		items += html(R"(<li>{}<div class="muted">{}</div><div class="snippet">{}</div></li>)", outside_link(url, title.empty() ? url : title), domain.empty() ? url : domain, page.at("snippet").as_string());
	}
	return items.empty() ? Html() : html(R"(<ol class="found">{}</ol>)", items);
}

Html search_layer(const Json& raw) {
	const Html pages = found_pages(raw.at("results"));
	if (pages.empty()) return {};
	return html(R"(<section class="panel"><h3>⚡ 検索結果 {}</h3>{}</section>)", badge(raw.at("engine") == Json("bing") ? "Bing・AI なし" : "DuckDuckGo・AI なし"), pages);
}

Html preview_layer(const Json& preview) {
	const std::string& overview = preview.at("ai_overview").as_string();
	const Html pages = found_pages(preview.at("results"));
	if (overview.empty() && pages.empty()) return {};
	return html(R"(<section class="panel"><h3>⚡ 下見</h3><div class="overview">{}</div>{}</section>)", markdown(overview), pages);
}

Html pending_view(const Json& session) {
	const bool has_raw = session.at("raw_results").is_object();
	const bool has_preview = session.at("preview").is_object();
	const std::string next = has_preview ? "詳しい調査を続けています…済むと、もっと整理された結果になります。"
		: has_raw ? "AI が下見をしています…続けて、詳しい調査が走ります。"
		: "「" + session.at("query").as_string() + "」を検索しています…数秒で検索結果、そのあとに AI のまとめが出ます。";
	return html(R"({}{}<p class="panel pulse muted">{}</p>)", search_layer(session.at("raw_results")), preview_layer(session.at("preview")), next);
}

//選んだものは、上の帯のボタンでまとめて保存する (form="picked")
Html source_card(const Json& source) {
	const std::string& url = source.at("url").as_string();
	Html topics;
	for (const Json& topic : source.at("topics").items()) topics += badge(plain(topic));
	return html(R"(<li><label class="check"><input type="checkbox" name="urls" value="{}" form="picked"><b>{}</b></label><div class="url">{}</div><p class="snippet">{}</p><div>{}</div></li>)",
		url, source.at("title").as_string(), outside_link(url, url), source.at("snippet").as_string(), topics);
}

Html sources_view(const Json& sources, const DigPlace& place, const std::string& id) {
	if (sources.items().empty()) return empty_note("集まった記事はありません");
	Html items;
	for (const Json& source : sources.items()) items += source_card(source);
	return html(R"(<form id="picked" class="picked" method="post" action="{}" data-picked="urls" data-part="dig-result" hidden>
<span><b>0</b> 件選択中</span><button data-while="保存中…">選んだ記事をブックマークする</button><button class="ghost" type="reset">選択を外す</button></form><ul class="rows sources">{}</ul>)",
		Link(place.address("/" + id + "/save")), items);
}

Html erase_button(const Json& session, const DigPlace& place, const std::string& id) {
	const std::string question = "このディグを削除しますか？\n「" + js::slice_units(session.at("query").as_string(), kNamedUnits) + "」";
	return action_button({ .action = place.address("/" + id + "/delete"), .label = "削除", .style = "danger", .question = question, .part = kPlaceParts });
}

Html done_actions(const Json& session, const DigPlace& place, const std::string& id) {
	const Html parent = place.parent_word.empty() ? Html() : html(R"(<span class="muted">雲の語「{}」から</span>)", place.parent_word);
	return html(R"(<div class="actions">{}{}{}{}</div>)",
		action_button({ .action = place.address("/" + id + "/cloud"), .label = "🌐 このディグから雲を作る", .part = kPlaceParts }),
		action_button({ .action = place.address("/" + id + "/dictionary"), .label = "📖 辞書に追加", .part = "popup" }),
		erase_button(session, place, id), parent);
}

Html session_view(const Visit& visit, const DigPlace& place, const Json& session, const Json& history) {
	const std::string& status = session.at("status").as_string();
	if (status == "pending") return pending_view(session);
	const std::string id = plain(session.at("id"));
	if (status == "error") {
		const std::string& error = session.at("error").as_string();
		return html(R"(<div class="panel"><p class="failure">失敗しました: {}</p><div class="actions">{}</div></div>)", error.empty() ? "理由は分かりません" : error, erase_button(session, place, id));
	}
	const Json& result = session.at("result");
	const std::string& summary = result.at("summary").as_string();
	return html(R"({}{}{}{})", summary.empty() ? Html() : html(R"(<div class="panel">{}</div>)", markdown(summary)), word_graph_view(session, history, hidden_words(visit), place), done_actions(session, place, id), sources_view(result.at("sources"), place, id));
}

}

Html result_part(const Visit& visit, const DigPlace& place, const Json& session, const Json& history) {
	if (session.is_null()) return html(R"(<section id="dig-result"></section>)");
	const Following research = follow(visit, session.at("status") == Json("pending"), "dig-session", plain(session.at("id")), kPendingRefresh);
	return html(R"(<section id="dig-result" data-refresh="{}" data-chain="{}"><div class="part-head"><h2>🔎 {}</h2><a class="close" href="{}" data-part="{}" aria-label="閉じる">×</a></div>{}</section>)",
		research.seconds, research.chains, session.at("query").as_string(), Link(place.with_opened("").address()), kPlaceParts, session_view(visit, place, session, history));
}

}
