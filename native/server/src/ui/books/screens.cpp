// Domain: web-frontend
#include "ui/books/screens.hpp"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/books/finds_view.hpp"
#include "ui/books/settings_view.hpp"
#include "ui/books/shelf_place.hpp"
#include "ui/books/shelf_view.hpp"
#include "ui/format.hpp"

namespace memoria::server::ui {

using namespace book_screen;
using portus::Json;
using portus::Reply;

namespace {

constexpr std::size_t kMaxImportForm = 192 * 1024 * 1024;		//API の上限 (64 MiB) の文字を、フォームの形 (%E3…) で送ると 3 倍になる

Html help() {
	return html(R"(<h3>📚 本</h3><p>良かった本を残しておくと、その著者とシリーズの新刊を週に 1 度見に行き、好みの傾向から次の 1 冊を薦めます。</p>
<ul><li>登録するときは題名だけで足ります。出版社や表紙は、あとから「書誌を補完」でも入れられます</li><li>評価を付けた本だけが、新刊と薦める本の手がかりになります</li><li>Discord の /book でも登録できます</li></ul>)");
}

std::string api_of(const Visit& visit, const char* kind = "") {
	return std::string(kApi) + kind + "/" + path_part(visit.variable("id"));
}

Reply show(Visit& visit) {
	const Json config = visit.get(std::string(kApi) + "/config");
	const Html body = html(R"(<section class="panel"><div class="toolbar"><h2>📚 本</h2><span class="grow"></span>
<form class="inline" method="post" action="/ui/books/fill" data-part="book-shelf"><button class="ghost" data-while="調べています…">書誌を補完</button></form></div>
<p class="muted">良かった本を残しておくと、その著者とシリーズの新刊を週に 1 度見に行き、好みの傾向から次の 1 冊を薦めます。</p></section>{}<div class="halves">{}{}</div>{}{}{})",
		add_form(), releases_view(visit), suggestions_view(visit), shelf_view(visit, ShelfPlace::read(visit), config), import_form(visit), settings_form(config));
	return visit.show({ .tab = "books", .body = body, .styles = { "books.css" }, .help = help() });
}

//題名から調べた書誌。見つからなければ null。warning は、調べられなかった所があるときの断り
struct FoundBook {
	Json book;
	std::string warning;
};

FoundBook look_up(const Visit& visit, const std::string& title, const std::string& author) {
	Json question = Json::object({ { "query", title } });
	if (!author.empty()) question.set("author", author);
	try {
		const Json found = visit.send("POST", std::string(kApi) + "/lookup", question);
		return { found.at("match"), plain(found.at("warning")) };
	} catch (const Refused&) {
		return { Json(), "書誌情報を取得できませんでした" };		//調べられなくても、書いたとおりに登録する
	}
}

Reply add(Visit& visit) {
	const Form& form = visit.form();
	const std::string title = form.trimmed("title");
	if (title.empty()) throw std::invalid_argument("題名を書いてください");
	const std::string author = form.trimmed("author");
	const FoundBook found = look_up(visit, title, author);
	const double rating = form.number("rating").value_or(0);
	const auto or_else = [&](const char* key, Json fallback) { return found.book.at(key).is_null() ? std::move(fallback) : found.book.at(key); };
	Json book = Json::object({ { "title", or_else("title", title) }, { "authors", author.empty() ? or_else("authors", Json::array()) : Json::array({ author }) } });
	for (const char* key : { "isbn13", "publisher", "series", "publishedOn", "coverUrl" }) book.set(key, found.book.at(key));
	book.set("source", or_else("source", "manual"));
	book.set("rating", rating > 0 ? Json(rating) : Json());
	book.set("review", form.text_or_null("review"));
	visit.send("POST", kApi, book);
	return visit.back(kPath, "登録しました" + (found.warning.empty() ? "" : " — " + found.warning));
}

Reply rate(Visit& visit) {
	const double rating = visit.form().number("rating").value_or(0);
	visit.send("PATCH", api_of(visit), Json::object({ { "rating", rating > 0 ? Json(rating) : Json() } }));
	return visit.back(kPath);
}

Reply erase(Visit& visit) {
	visit.send("DELETE", api_of(visit));
	return visit.back(kPath, "削除しました");
}

//調べられなかった所の数
std::string failures_in(const Json& result) {
	const std::size_t count = result.at("errors").items().size();
	return count > 0 ? " (調べられなかったもの " + std::to_string(count) + " 件)" : "";
}

Reply fill_bibliography(Visit& visit) {
	const Json result = visit.send("POST", std::string(kApi) + "/enrich-missing", Json::object()).at("result");
	int filled = 0;
	for (const Json& book : result.at("results").items()) filled += book.at("filled").items().empty() ? 0 : 1;
	return visit.back(kPath, "書誌の欠けた " + plain(result.at("targets")) + " 冊を調べて、" + std::to_string(filled) + " 冊を補いました");
}

Reply check_releases(Visit& visit) {
	const Json result = visit.send("POST", std::string(kApi) + "/new-releases/check", Json::object()).at("result");
	return visit.back(kPath, plain(result.at("checkedTargets")) + " 件の著者とシリーズを調べて、新刊が " + std::to_string(result.at("found").items().size()) + " 件ありました" + failures_in(result));
}

Reply hide_release(Visit& visit) {
	visit.send("POST", api_of(visit, "/new-releases") + "/dismiss", Json::object());
	return visit.back(kPath);
}

Reply make_suggestions(Visit& visit) {
	const Json result = visit.send("POST", std::string(kApi) + "/suggestions/refresh", Json::object()).at("result");
	return visit.back(kPath, "候補を " + std::to_string(result.at("suggestions").items().size()) + " 件出しました" + failures_in(result));
}

Reply hide_suggestion(Visit& visit) {
	visit.send("POST", api_of(visit, "/suggestions") + "/dismiss", Json::object());
	return visit.back(kPath);
}

Reply import_records(Visit& visit) {
	const std::string text = visit.form().text("text");
	if (visit.form().trimmed("text").empty()) throw std::invalid_argument("取り込む中身を貼り付けてください");
	const Json result = visit.send("POST", std::string(kApi) + "/import", Json::object({ { "text", text }, { "format", "auto" } })).at("result");
	return visit.back(kPath, plain(result.at("parsed")) + " 件を読み取り、" + plain(result.at("inserted")) + " 冊を足して " + plain(result.at("updated")) + " 冊を直しました");
}

Reply save_settings(Visit& visit) {
	visit.send("PUT", std::string(kApi) + "/config", edited_config(visit.form(), visit.get(std::string(kApi) + "/config")));
	return visit.back(kPath, "設定を保存しました");
}

}

void add_book_screens(Screens& screens) {
	const std::string path = kPath;
	screens.show(path, show);
	screens.act(path + "/add", add);
	screens.act(path + "/fill", fill_bibliography);
	screens.act(path + "/import", import_records, kMaxImportForm);
	screens.act(path + "/settings", save_settings);
	screens.act(path + "/releases/check", check_releases);
	screens.act(path + "/releases/{id}/hide", hide_release);
	screens.act(path + "/suggestions/make", make_suggestions);
	screens.act(path + "/suggestions/{id}/hide", hide_suggestion);
	screens.act(path + "/{id}/rate", rate);
	screens.act(path + "/{id}/delete", erase);
}

}
