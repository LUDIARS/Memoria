// Domain: web-frontend
#include "ui/ai/article_view.hpp"

#include <cstddef>
#include <string>

#include "ui/address.hpp"
#include "ui/ai/source_refs.hpp"
#include "ui/ai/tag_filter.hpp"
#include "ui/format.hpp"
#include "ui/markdown.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;

namespace {

constexpr std::size_t kArticlesAtOnce = 30;

std::string facts_of(const Json& article) {
	std::string facts = article.at("origin").as_string() == "requested" ? "📝 依頼" : "🌅 ダイジェスト";
	if (const std::string& day = article.at("for_date").as_string(); !day.empty()) facts += " · 対象 " + day;
	if (const Json& created = article.at("created_at"); !created.as_string().empty()) facts += " · " + date_only(created) + " 生成";
	return facts;
}

std::string title_of(const Json& article) {
	const std::string& title = article.at("title").as_string();
	return title.empty() ? "(無題)" : title;
}

Html card(const ArticlePlace& place, const Json& article) {
	const std::string id = plain(article.at("id"));
	return html(R"(<article class="card" id="article-{}"><h3><a class="cover" href="{}" data-part="detail">{}</a></h3><p class="muted">{}{}</p>{}</article>)",
		id, Link(place.with_opened(id).address()), title_of(article), facts_of(article), article.at("note_id").is_null() ? "" : " · 📓 Tabula に登録済み", tag_links(article.at("tags")));
}

std::string_view nothing_text(const ArticlePlace& place) {
	return place.is_filtered() ? "条件に合う記事がありません。絞り込みを変えてみてください。"
		: "まだ AI 記事がありません。毎朝 6:00 に、前の日の作業から作ります。「記事ネタ」から書くように頼むか、📅 日記の「AIノートをまとめて生成」でさかのぼって作れます。";
}

}

Html article_list(const ArticlePlace& place, const Json& articles) {
	const Slice slice = slice_of(articles, place.offset, kArticlesAtOnce);
	Html cards;
	for (const Json& article : slice.items) cards += card(place, article);
	return html(R"({}<div id="articles" class="cards">{}</div>{})", slice.total == 0 ? empty_note(nothing_text(place)) : Html(), cards,
		more_bar({ .list = "articles", .next = place.with_offset(slice.end).address(), .shown = slice.end, .total = slice.total }));
}

Html article_detail(const ArticlePlace& place, const Json& article, const Html& note) {
	const std::string id = plain(article.at("id"));
	const Html send = action_button({ .action = std::string(kArticlePath) + "/" + id + "/tabula", .label = article.at("note_id").is_null() ? "📓 Tabula に登録" : "📓 Tabula に登録し直して開く", .part = "detail" });
	return detail_panel(title_of(article), place.with_opened("").address(), html(R"(<p class="muted">{}</p>{}{}{}<div class="actions">{}<a class="button ghost" href="/api/ai/articles/{}/export.md" download>📥 .md で書き出す</a></div><div class="written">{}</div>)",
		facts_of(article), tag_links(article.at("tags")), source_badges(article.at("source_refs")), note, send, id, markdown(article.at("body_md").as_string())));
}

}
