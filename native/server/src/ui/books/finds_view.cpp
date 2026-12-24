// Domain: web-frontend
#include "ui/books/finds_view.hpp"

#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/books/book_card.hpp"
#include "ui/books/shelf_place.hpp"
#include "ui/format.hpp"
#include "ui/links.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::book_screen {

using portus::Json;

namespace {

Html details_link(const Json& book) {
	const std::string& url = book.at("url").as_string();
	return web_link(url) ? outside_link(url, "詳しく ↗") : Html();
}

Html hide_button(const std::string& path, std::string_view label, std::string_view part) {
	return action_button({ .action = std::string(kPath) + path + "/hide", .label = label, .style = "ghost small", .part = part });
}

Html release_card(const Json& release) {
	const std::string id = plain(release.at("id"));
	const std::string& published = release.at("publishedOn").as_string();
	return book_card("release-" + id, release, html(R"(<div class="muted">{}{} の新刊 {}</div>)", published.empty() ? "" : published + " 発売 · ", release.at("watchValue").as_string(), details_link(release)),
		hide_button("/releases/" + id, "見た", "book-releases"));
}

std::string_view origin_label(std::string_view origin) {
	if (origin == "llm") return "AI のおすすめ";
	if (origin == "rakuten_ranking") return "楽天の売れ筋";
	return origin == "google_rating" ? "Google で高評価" : origin;
}

Html suggestion_card(const Json& book) {
	const std::string id = plain(book.at("id"));
	const Json& rating = book.at("rating");
	return book_card("suggestion-" + id, book, html(R"(<div>{} <span class="muted">{}</span> {}</div><p class="review">{}</p>)", badge(origin_label(book.at("origin").as_string())), rating.as_number() > 0 ? "★" + fixed(rating.as_number(), 1) : std::string(),
		details_link(book), book.at("reason").as_string()), hide_button("/suggestions/" + id, "興味なし", "book-suggestions"));
}

Html list_of(const Json& books, Html (*card)(const Json&), std::string_view nothing) {
	Html cards;
	for (const Json& book : books.items()) cards += card(book);
	return cards.empty() ? empty_note(nothing) : html(R"(<ul class="books">{}</ul>)", cards);
}

}

Html releases_view(const Visit& visit) {
	const Json found = visit.get(std::string(kApi) + "/new-releases");
	Html watched;
	for (const Json& target : found.at("watchTargets").items()) {
		const double books = target.at("bookCount").as_number();
		watched += html(R"({} )", badge(target.at("value").as_string() + (books > 1 ? " ×" + grouped(books) : "")));
	}
	return html(R"(<section id="book-releases" class="panel"><div class="toolbar"><h3>📖 新刊</h3><span class="grow"></span>{}</div><p>{}</p>{}</section>)",
		action_button({ .action = std::string(kPath) + "/releases/check", .label = "新刊をチェック", .part = "book-releases", .waiting = "探しています…" }),
		watched.empty() ? html(R"(<span class="muted">本に評価を付けると、その著者とシリーズの新刊を見に行きます。</span>)") : watched, list_of(found.at("newReleases"), release_card, "新刊はまだありません。"));
}

Html suggestions_view(const Visit& visit) {
	const Json found = visit.get(std::string(kApi) + "/suggestions");
	return html(R"(<section id="book-suggestions" class="panel"><div class="toolbar"><h3>💡 読んでみては</h3><span class="grow"></span>{}</div>{}</section>)",
		action_button({ .action = std::string(kPath) + "/suggestions/make", .label = "おすすめを作る", .part = "book-suggestions", .waiting = "選んでいます…" }), list_of(found.at("suggestions"), suggestion_card, "「おすすめを作る」を押すと、本棚の傾向から候補を出します。"));
}

}
