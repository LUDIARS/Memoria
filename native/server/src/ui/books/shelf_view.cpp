// Domain: web-frontend
#include "ui/books/shelf_view.hpp"

#include <array>
#include <string>

#include "ui/address.hpp"
#include "ui/books/book_card.hpp"
#include "ui/format.hpp"
#include "ui/page_slice.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::book_screen {

using portus::Json;

namespace {

constexpr int kStars = 5;
constexpr std::size_t kPageSize = 60;
constexpr std::string_view kShowsAll = "all";
constexpr std::array kRatings = std::to_array<Choice>({ { "0", "評価なし" }, { "1", "★1" }, { "2", "★2" }, { "3", "★3" }, { "4", "★4" }, { "5", "★5" } });

std::string stars(const Json& rating) {
	const int count = static_cast<int>(rating.as_number());
	std::string out;
	for (int star = 1; star <= kStars; ++star) out += star <= count ? "★" : "☆";
	return count > 0 ? out : "未評価";
}

Html about_book(const Json& book) {
	std::string published;
	for (const char* key : { "publisher", "publishedOn" }) {
		const std::string& text = book.at(key).as_string();
		if (!text.empty()) published += (published.empty() ? "" : " / ") + text;
	}
	const std::string& read_on = book.at("readOn").as_string();
	const std::string& review = book.at("review").as_string();
	Html tags;
	for (const Json& tag : book.at("tags").items()) tags += badge(tag.as_string());
	return html(R"(<div><span class="stars">{}</span> <span class="muted">{}{}</span></div>{}{})", stars(book.at("rating")), published, read_on.empty() ? std::string() : (published.empty() ? "" : " · ") + read_on + " 読了",
		review.empty() ? Html() : html(R"(<p class="review">{}</p>)", review), tags.empty() ? Html() : html(R"(<div>{}</div>)", tags));
}

Html shelf_card(const Json& book) {
	const std::string id = plain(book.at("id"));
	const std::string base = std::string(kPath) + "/" + id;
	//評価を下げると「お気に入り」から外れ、見る著者も変わる
	const Html rating = html(R"(<form class="inline" method="post" action="/ui/books/{}/rate" data-auto data-part="{}"><select name="rating" aria-label="評価">{}</select><noscript><button class="ghost small">変える</button></noscript></form>)", id, kShelfParts,
		choices(kRatings, std::to_string(static_cast<int>(book.at("rating").as_number()))));
	return book_card("book-" + id, book, about_book(book), html(R"({}{})", rating, action_button({ .action = base + "/delete", .label = "削除", .style = "danger small", .question = "「" + book.at("title").as_string() + "」を本棚から削除しますか？", .part = kShelfParts })));
}

}

ShelfPlace ShelfPlace::read(const Visit& visit) {
	return { .words = visit.query("q"), .shows_all = visit.query("show") == kShowsAll, .offset = offset_of(visit.query("offset")) };
}

std::string ShelfPlace::address(std::size_t from) const {
	return ui::address(kPath, { { "q", words }, { "show", shows_all ? kShowsAll : "" }, { "offset", from > 0 ? std::to_string(from) : "" } });
}

Html add_form() {
	return html(R"form(<section class="panel"><h3>良かった本を登録</h3><form class="foundation-form" method="post" action="/ui/books/add" data-part="book-add {}"><div id="book-add"><div class="book-add">
<input type="text" name="title" placeholder="題名" aria-label="題名" maxlength="200" autocomplete="off" required><input type="text" name="author" placeholder="著者 (任意)" aria-label="著者" maxlength="120" autocomplete="off">
<select name="rating" aria-label="評価">{}</select><button data-while="調べて登録しています…">登録</button></div>
<textarea name="review" rows="2" maxlength="4000" placeholder="感想 (任意)。次に薦める本を選ぶ材料になります" aria-label="感想"></textarea></div></form>
<p class="muted">出版社・ISBN・表紙は、題名から調べて入れます。</p></section>)form", kShelfParts, choices(kRatings, "5"));
}

Html shelf_view(const Visit& visit, const ShelfPlace& place, const Json& config) {
	const std::string favorite_rating = plain(config.at("watchMinRating"));
	const Json found = visit.get(address(kApi, { { "q", place.words }, { "minRating", place.shows_all ? "" : std::string_view(favorite_rating) }, { "limit", std::to_string(kPageSize) }, { "offset", std::to_string(place.offset) } }));
	const Json& counts = found.at("counts");
	const std::size_t count = found.at("books").items().size();
	Html cards;
	for (const Json& book : found.at("books").items()) cards += shelf_card(book);
	const std::array shown = std::to_array<Choice>({ { "", "お気に入りだけ" }, { kShowsAll, "全部の本" } });
	const std::size_t end = place.offset + count;
	//何冊当てはまるかは API が返さないので、ちょうど 1 回分あれば続きがあるとみなす
	const Html more = count == kPageSize ? html(R"(<a class="button ghost" href="{}" data-append="books">もっと表示</a>)", Link(place.address(end))) : Html();
	const std::string_view nothing = place.words.empty() ? "まだ登録がありません。上のフォームか、Discord の /book で登録してください。" : "当てはまる本はありません。";
	return html(R"(<section id="book-shelf" class="panel"><form class="toolbar" method="get" action="{}" data-auto data-part="book-shelf"><h3>🗂 本棚</h3><input type="search" name="q" value="{}" placeholder="題名・著者・タグで検索" aria-label="本棚の検索">
<select name="show" aria-label="出す本">{}</select><span class="muted">全部で {} 冊 / お気に入り (★{} から) {} 冊</span></form>{}<ul id="books" class="books">{}</ul><div id="books-more" class="more-bar">{}</div></section>)",
		Link(kPath), place.words, choices(shown, place.shows_all ? kShowsAll : ""), grouped(counts.at("total").as_number()), favorite_rating, grouped(counts.at("favorites").as_number()), count == 0 && place.offset == 0 ? empty_note(nothing) : Html(), cards, more);
}

}
