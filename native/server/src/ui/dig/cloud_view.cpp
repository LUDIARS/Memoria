// Domain: web-frontend
#include "ui/dig/cloud_view.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "js/coerce.hpp"
#include "ui/address.hpp"
#include "ui/dig/cloud_tree_view.hpp"
#include "ui/following.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/markdown.hpp"
#include "ui/parts.hpp"
#include "ui/words/word_list.hpp"

namespace memoria::server::ui::dig_screen {

using portus::Json;

namespace {

constexpr std::string_view kPendingRefresh = "4";

Html cloud_link(const DigPlace& place, const std::string& id, std::string_view label) {
	return html(R"(<a class="button ghost small" href="{}" data-part="{}">{}</a> )", Link(place.with_cloud(id).address()), kPlaceParts, label);
}

//どこから来た雲か: 親の雲と、その中の語。まとめた雲は、もとの雲
Html origin_line(const Json& cloud, const DigPlace& place) {
	Html parts;
	if (js::truthy(cloud.at("parent_cloud_id"))) parts += cloud_link(place, plain(cloud.at("parent_cloud_id")), "⬆ 親の雲");
	const Json& merged = cloud.at("result").at("merged_from");
	if (const std::string& word = cloud.at("parent_word").as_string(); !word.empty() && merged.items().empty()) parts += html(R"(<span class="muted">語「{}」から</span> )", word);
	if (!merged.items().empty()) parts += html(R"(<span class="muted">合体元:</span> )");
	for (const Json& item : merged.items()) parts += cloud_link(place, plain(item.at("id")), item.at("label").as_string());
	return parts.empty() ? Html() : html(R"(<p>{}</p>)", parts);
}

Html related_pages(const Json& pages) {
	Html items;
	for (const Json& page : pages.items()) {
		const std::string& url = page.at("url").as_string();
		items += html(R"(<li>{}<div class="muted">{}</div><div class="snippet">{}</div></li>)", outside_link(url, page.at("title").as_string()), url, page.at("snippet").as_string());
	}
	return items.empty() ? Html() : html(R"(<h3>関連ページ</h3><ul class="found">{}</ul>)", items);
}

Html words_part(const Visit& visit, const Json& cloud, const DigPlace& place) {
	Json shown = Json::array();
	std::size_t dropped = 0;
	for (const Json& word : cloud.at("result").at("words").items()) {
		const bool is_kept = js::truthy(word.at("kept"));
		if (is_kept || place.shows_dropped) shown.push_back(word);
		dropped += is_kept ? 0 : 1;
	}
	const std::string label = place.shows_dropped ? "関係の薄い語を隠す" : "関係の薄い語も出す (" + std::to_string(dropped) + ")";
	const Html toggle = dropped == 0 ? Html() : html(R"(<a class="button ghost small" href="{}" data-part="cloud-words">{}</a>)", Link(place.with_dropped(!place.shows_dropped).address()), label);
	return html(R"(<div id="cloud-words"><h3>ワードクラウド {}</h3>{}</div>)", toggle,
		word_list(visit, shown, WordPlace{ .source = cloud.at("label").as_string(), .dig_screen = place.address(), .cloud = plain(cloud.at("id")) }));
}

Html merge_button(const Visit& visit, const DigPlace& place) {
	const std::size_t siblings = visit.get("/api/wordcloud/" + path_part(place.cloud) + "/siblings").at("items").items().size();
	if (siblings == 0) return {};
	const std::string label = "🔀 兄弟の雲をまとめる (" + std::to_string(siblings) + ")";
	return action_button({ .action = place.address("/cloud/merge"), .label = label, .part = kPlaceParts });
}

//テーマと検索エンジンは、上の欄と同じものを使う
Html own_word_form(const DigPlace& place) {
	return html(R"(<form class="toolbar" method="post" action="{}" data-part="{} popup"><input class="grow" type="text" name="word" required placeholder="自分でワードを入れて掘る" aria-label="掘るワード"><button data-while="チェック中…">関連をチェックして掘る</button></form>)",
		Link(place.address("/cloud/word")), kPlaceParts);
}

Html done_view(const Visit& visit, const DigPlace& place, const Json& cloud) {
	const std::string& summary = cloud.at("result").at("summary").as_string();
	const Html tree = cloud_tree_view(visit.get("/api/wordcloud/" + path_part(place.cloud) + "/graph?radius=3"), place);
	return html(R"({}{}{}{}{}{}{})", origin_line(cloud, place), markdown(summary), words_part(visit, cloud, place), own_word_form(place), merge_button(visit, place),
		tree.empty() ? Html() : html(R"(<h3>雲のつながり</h3>{})", tree), related_pages(cloud.at("related_pages")));
}

}

Html cloud_part(const Visit& visit, const DigPlace& place) {
	const std::optional<Json> cloud = place.cloud.empty() ? std::nullopt : visit.find("/api/wordcloud/" + path_part(place.cloud));
	if (!cloud) return html(R"(<section id="dig-cloud"></section>)");
	const std::string& status = cloud->at("status").as_string();
	const Html body = status == "pending" ? html(R"(<p class="pulse muted">語を抜き出しています…</p>)")
		: status == "error" ? html(R"(<p class="failure">失敗しました: {}</p>)", cloud->at("error").as_string())
		: done_view(visit, place, *cloud);
	const Following making = follow(visit, status == "pending", "word-cloud", place.cloud, kPendingRefresh);
	return html(R"(<section id="dig-cloud" class="panel" data-refresh="{}" data-chain="{}"><div class="part-head"><h2>🌐 {}</h2><a class="close" href="{}" data-part="{}" aria-label="閉じる">×</a></div>{}</section>)",
		making.seconds, making.chains, cloud->at("label").as_string(), Link(place.with_cloud("").address()), kPlaceParts, body);
}

}
