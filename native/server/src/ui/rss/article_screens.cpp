// Domain: web-frontend
#include <algorithm>
#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <portus/json.hpp>
#include <portus/util.hpp>

#include "ui/address.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"
#include "ui/rss/article_card.hpp"
#include "ui/rss/news_page.hpp"
#include "ui/rss/screens.hpp"

namespace memoria::server::ui::rss_screen {

using portus::Json;
using portus::Reply;

namespace {

constexpr std::size_t kArticlesAtOnce = 60;

struct ArticleView {
	std::string_view name;
	std::string_view sort;
	std::string_view starred;
	std::string_view nothing;
};
constexpr std::array kViews = std::to_array<ArticleView>({
	{ "discover", "score", "", "記事がありません。フィードを登録し、興味テーマを設定してください。" },
	{ "latest", "published", "", "まだ記事がありません。フィードを登録してください。" },
	{ "starred", "published", "1", "スターを付けた記事はまだありません。" },
});

const ArticleView& view_named(std::string_view name) {
	const auto found = std::ranges::find(kViews, name, &ArticleView::name);
	return found == kViews.end() ? kViews.front() : *found;
}

Reply show_list(const Visit& visit, const ArticleView& view, std::size_t offset) {
	//全部で何件かを API は返さないので、1 件多く頼んで、続きがあるかを見る
	const Json listed = visit.get(address("/api/rss/articles", { { "sort", view.sort }, { "starred", view.starred }, { "limit", std::to_string(kArticlesAtOnce + 1) }, { "offset", std::to_string(offset) } }));
	const auto& articles = listed.at("items").items();
	const CardPlace place{ .view = view.name, .offset = offset, .now_ms = portus::now_ms() };
	Html cards;
	for (std::size_t i = 0; i < std::min(kArticlesAtOnce, articles.size()); ++i) cards += article_card(articles[i], place);
	const std::string next = address(view_address(view.name), { { "offset", std::to_string(offset + kArticlesAtOnce) } });
	const Html more = articles.size() <= kArticlesAtOnce ? Html() : html(R"(<a class="button ghost" href="{}" data-append="news">もっと表示</a>)", Link(next));
	return show_view(visit, view.name, html(R"({}<div id="news" class="news-list">{}</div><div id="news-more" class="more-bar">{}</div>)", articles.empty() && offset == 0 ? empty_note(view.nothing) : Html(), cards, more));
}

//押した札のある所を、移らずにもう一度作って答える (続きのページの札でも、番地を変えずに差し替わる)
Reply show_same_place(Visit& visit) {
	return show_list(visit, view_named(visit.form().text("view")), offset_of(visit.form().text("offset")));
}

std::string api_of(const Visit& visit, std::string_view action) {
	return "/api/rss/articles/" + path_part(visit.variable("id")) + "/" + std::string(action);
}

Reply set_read(Visit& visit) {
	visit.send("POST", api_of(visit, "read"), Json::object({ { "read", visit.form().text("value") == "1" } }));
	return show_same_place(visit);
}

Reply set_starred(Visit& visit) {
	visit.send("POST", api_of(visit, "star"), Json::object({ { "starred", visit.form().text("value") == "1" } }));
	return show_same_place(visit);
}

//採点と要約の応答の記事に、一覧と同じくフィードの題と種類を付ける
Json with_feed(const Visit& visit, Json article) {
	const Json feeds = visit.get("/api/rss/feeds").at("items");
	for (const Json& feed : feeds.items()) {
		if (feed.at("id") != article.at("feed_id")) continue;
		article.set("feed_title", feed.at("title"));
		article.set("feed_kind", feed.at("kind"));
	}
	return article;
}

//採点し直すと並ぶ所が変わるので、その札だけで答える
Reply show_one(Visit& visit, const Json& article) {
	const ArticleView& view = view_named(visit.form().text("view"));
	const CardPlace place{ .view = view.name, .offset = offset_of(visit.form().text("offset")), .now_ms = portus::now_ms() };
	return show_view(visit, view.name, html(R"(<div class="news-list">{}</div><p><a href="{}">◀ 一覧へ戻る</a></p>)", article_card(with_feed(visit, article), place), Link(view_address(view.name))));
}

Reply score(Visit& visit) {
	const Json scored = visit.send("POST", api_of(visit, "score"), Json::object());
	if (scored.at("score").is_null()) throw std::invalid_argument("採点できませんでした。興味テーマがあるかと、AI の設定を確かめてください");
	return show_one(visit, scored.at("article"));
}

Reply summarize(Visit& visit) {
	return show_one(visit, visit.send("POST", api_of(visit, "summarize"), Json::object()).at("article"));
}

}

void add_article_screens(Screens& screens) {
	for (const ArticleView& view : kViews) {
		screens.show(view_address(view.name), [&view](Visit& visit) { return show_list(visit, view, offset_of(visit.query("offset"))); });
	}
	const std::string article = view_address("articles/{id}/");
	screens.act(article + "read", set_read);
	screens.act(article + "star", set_starred);
	screens.act(article + "score", score);
	screens.act(article + "summarize", summarize);
}

}
