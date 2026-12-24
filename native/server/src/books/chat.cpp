// Domain: books
#include "books/chat.hpp"

#include <algorithm>
#include <exception>
#include <vector>

#include "books/book_settings.hpp"
#include "books/import.hpp"
#include "books/lookup.hpp"
#include "books/releases.hpp"
#include "books/shelf.hpp"
#include "books/suggestions.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "net/web_url.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr std::size_t kMaxLines = 20;
constexpr std::size_t kMaxSuggestions = 10;
constexpr std::size_t kMaxMessageUnits = 1900;
constexpr double kMaxListed = 100;
constexpr double kMaxAnnounced = 20;

std::string joined(const std::vector<std::string>& names) {
	std::string text;
	for (const std::string& name : names) text += (text.empty() ? "" : ", ") + name;
	return text;
}

std::string by(const std::vector<std::string>& authors) {
	return authors.empty() ? "" : " / " + joined(authors);
}

std::string by(const Json& authors) {
	std::vector<std::string> names;
	for (const Json& author : authors.items()) names.push_back(author.as_string());
	return by(names);
}

std::string stars(const std::optional<double>& rating) {
	std::string text;
	for (int i = 0; i < static_cast<int>(rating.value_or(0)); ++i) text += "★";
	return text.empty() ? "—" : text;
}

//開いてよい番地なら、次の行に置く形で
std::string link_line(const Json& written) {
	const std::optional<net::WebUrl> url = net::parse_web_url(written.as_string());
	const bool is_plain = url && net::is_http(*url) && url->username.empty() && url->password.empty();
	return is_plain ? "\n  " + url->href() : "";
}

std::string count_text(std::size_t count) {
	return std::to_string(count);
}

//評価と、新刊を追う対象になるか
std::string rating_line(const Book& book, int watched_from) {
	const std::string from = "★" + std::to_string(watched_from) + " 以上";
	if (!book.rating) return "評価は？ " + from + "で新刊チェックの対象になります。";
	return stars(book.rating) + (*book.rating >= watched_from ? " — この著者・シリーズは新刊チェックの対象になりました。" : " — 新刊チェックの対象は" + from + "です。");
}

std::string releases_text(const Json& releases, const std::string& heading) {
	std::string text = "**" + heading + "**\n";
	const Json::Array& items = releases.items();
	for (std::size_t i = 0; i < std::min(items.size(), kMaxLines); ++i) {
		const Json& release = items[i];
		const std::string& published = release.at("publishedOn").as_string();
		text += "\n・**" + release.at("title").as_string() + "**" + by(release.at("authors")) + (published.empty() ? "" : " — " + published + " 発売")
			+ "  〔" + release.at("watchValue").as_string() + "〕" + link_line(release.at("url"));
	}
	if (items.size() > kMaxLines) text += "\n…他 " + count_text(items.size() - kMaxLines) + " 件";
	return js::slice_units(text, kMaxMessageUnits);
}

std::string suggestions_text(const Json& suggestions) {
	const Json::Array& items = suggestions.items();
	if (items.empty()) return "サジェスト候補がありません。";
	std::string text = "**📖 読んでみては**\n";
	for (std::size_t i = 0; i < std::min(items.size(), kMaxSuggestions); ++i) {
		const Json& item = items[i];
		text += "\n・**" + item.at("title").as_string() + "**" + by(item.at("authors")) + "\n  " + item.at("reason").as_string() + link_line(item.at("url"));
	}
	return js::slice_units(text, kMaxMessageUnits);
}

//書誌が探せなくても、足すのはやめない
Lookup look_up_or_nothing(Jobs& jobs, const Config& config, const Favorite& written) {
	try {
		return look_up(jobs.lookup(), config, written.title, written.author);
	} catch (const std::exception&) {
		return {};
	}
}

}

AddedFavorite add_favorite(Jobs& jobs, const Favorite& written, std::int64_t now_ms) {
	const Config config = jobs.database().with(load_config);
	const Lookup lookup = look_up_or_nothing(jobs, config, written);
	const std::optional<Candidate> found = best_match(lookup.candidates, written.title);
	Candidate known;
	if (found) known = *found;
	else {
		known.title = written.title;
		known.source = "manual";
	}
	const Json input = Json::object({
		{ "title", known.title }, { "authors", json_list(written.author.empty() ? known.authors : std::vector{ written.author }) },
		{ "isbn13", json_or_null(known.isbn13) }, { "publisher", json_or_null(known.publisher) }, { "series", json_or_null(known.series) },
		{ "publishedOn", json_or_null(known.published_on) }, { "coverUrl", json_or_null(known.cover_url) },
		{ "rating", json_or_null(written.rating) }, { "review", json_or_null(written.memo) }, { "source", known.source },
	});
	const Book book = jobs.database().with([&](db::Database& db) { return insert(db, input, now_ms); });

	std::string text = "📚 登録しました — **" + book.title + "**" + by(book.authors);
	if (book.isbn13) text += "\nISBN " + *book.isbn13 + (book.publisher ? " · " + *book.publisher : "");
	if (known.source == "llm_inferred") text += "\n(書誌 API が引けなかったため AI の推定で補いました)";
	else if (lookup.warning) text += "\n(" + *lookup.warning + ")";
	return { book.id, text + "\n" + rating_line(book, config.watch_min_rating), !book.rating };
}

std::optional<std::string> rate(db::SharedDatabase& database, double id, int rating, std::int64_t now_ms) {
	return database.with([&](db::Database& db) -> std::optional<std::string> {
		const std::optional<Book> book = update(db, id, Json::object({ { "rating", rating } }), now_ms);
		if (!book) return std::nullopt;
		return "📚 **" + book->title + "**" + by(book->authors) + "\n" + rating_line(*book, load_config(db).watch_min_rating);
	});
}

std::string shelf_text(db::SharedDatabase& database, const std::string& words) {
	return database.with([&](db::Database& db) {
		const int favorite_from = load_config(db).watch_min_rating;
		Filter filter;
		filter.words = words;
		if (words.empty()) filter.min_rating = favorite_from;
		filter.limit = kMaxListed;
		const std::vector<Book> books = list(db, filter);
		const std::string label = words.empty() ? "お気に入り (★" + std::to_string(favorite_from) + " 以上)" : "\"" + words + "\" の検索結果";
		if (books.empty()) return "(" + label + " — 該当なし)";

		std::string text = "**📚 Memoria 本棚 — " + label + "**\n";
		for (std::size_t i = 0; i < std::min(books.size(), kMaxLines); ++i) {
			const Book& book = books[i];
			text += "\n・" + stars(book.rating) + " " + book.title + by(book.authors) + (book.read_on ? " (" + *book.read_on + " 読了)" : "");
		}
		if (books.size() > kMaxLines) text += "\n…他 " + count_text(books.size() - kMaxLines) + " 件";
		const Json total = counts(db);
		text += "\n\n" + count_text(books.size()) + " 件 / 蔵書 " + js::to_string(total.at("total")) + " 冊 (お気に入り " + js::to_string(total.at("favorites")) + " 冊)";
		return js::slice_units(text, kMaxMessageUnits);
	});
}

std::string check_releases_text(Jobs& jobs) {
	const std::optional<Json> result = jobs.check_releases();
	if (!result) return "新刊チェックはすでに実行中です。";
	const Json& checked = result->at("checkedTargets");
	if (checked.as_number() == 0) return "ウォッチ対象がありません。 まず `/book` で良かった本を登録してください。";
	if (const std::size_t errors = result->at("errors").items().size(); errors > 0) {
		return "書誌ソースの取得に失敗しました (" + count_text(errors) + " 件)。時間を置いて再試行してください。";
	}
	const Json& found = result->at("found");
	if (found.items().empty()) return "新刊はありませんでした (" + js::to_string(checked) + " 対象を確認)。";
	return releases_text(found, "📚 新刊 " + count_text(found.items().size()) + " 件");
}

std::string refresh_suggestions_text(Jobs& jobs) {
	const std::optional<Json> result = jobs.refresh_suggestions();
	if (!result) return "サジェスト生成はすでに実行中です。";
	const std::size_t errors = result->at("errors").items().size();
	const Json& suggestions = result->at("suggestions");
	if (errors > 0 && suggestions.items().empty()) return "サジェストの取得に失敗しました。候補は変更していません。";
	const Json& origins = result->at("byOrigin");
	const std::string warning = errors > 0 ? " / 一部取得失敗 " + count_text(errors) + " 件" : "";
	return suggestions_text(suggestions) + "\n\n(内訳: LLM " + js::to_string(origins.at("llm")) + " / 楽天売れ筋 " + js::to_string(origins.at("rakuten_ranking"))
		+ " / Google 高評価 " + js::to_string(origins.at("google_rating")) + warning + ")";
}

std::string suggestions_text(db::SharedDatabase& database) {
	return suggestions_text(database.with(list_suggestions));
}

void announce_news(db::SharedDatabase& database, const std::function<bool(const std::string&)>& announce, std::int64_t now_ms) {
	const Json releases = database.with([](db::Database& db) { return unannounced_releases(db, kMaxAnnounced); });
	if (const std::size_t count = releases.items().size(); count > 0 && announce(releases_text(releases, "新刊 " + count_text(count) + " 件"))) {
		std::vector<double> ids;
		for (const Json& release : releases.items()) ids.push_back(release.at("id").as_number());
		database.with([&](db::Database& db) { mark_announced(db, ids, now_ms); });
	}
	const bool is_due = database.with([&](db::Database& db) { return should_remind_import(db, now_ms); });
	if (is_due && announce("📚 読破記録の年次取り込みの時期です。\nAmazon の「データのリクエスト」から Kindle の履歴を書き出して、\nMemoria の 📚 本タブ →「読破記録を取り込む」に貼り付けてください。")) {
		database.with([&](db::Database& db) { mark_import_reminded(db, now_ms); });
	}
}

}
