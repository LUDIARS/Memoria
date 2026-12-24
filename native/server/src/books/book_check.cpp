// Domain: books
#include "books/book_check.hpp"

#include <algorithm>
#include <string>

#include "input_check/checker.hpp"
#include "net/web_url.hpp"

namespace memoria::server::books {

using input_check::Checker;
using input_check::Path;
using input_check::TextRule;
using portus::Json;

namespace {

constexpr std::size_t kMaxListed = 20;

Json text_list(Checker& check, const Json* value, const Path& path, const TextRule& rule) {
	Json out = Json::array();
	if (!check.array(value, path)) return out;
	const std::size_t count = value->items().size();
	for (std::size_t i = 0; i < count; ++i) out.push_back(check.text(&value->items()[i], input_check::child(path, i), rule));
	if (count > kMaxListed) check.add_size("array", true, kMaxListed, path, "have <=" + std::to_string(kMaxListed) + " items");
	return out;
}

//http(s) で、名前とパスワードの入っていない URL
Json web_address(Checker& check, const Json* value, const Path& path) {
	constexpr std::size_t kMaxChars = 500;
	const Json address = check.text(value, path, { .max = kMaxChars });
	if (!address.is_string()) return {};
	std::string text = address.as_string();
	const std::optional<net::WebUrl> url = check.url(text, path);
	if (!url || !net::is_http(*url) || !url->username.empty() || !url->password.empty()) check.add_custom(path, "HTTP(S) URL without embedded credentials required");
	std::erase_if(text, [](char c) { return c == '\t' || c == '\n' || c == '\r'; });
	return text;
}

CheckedBook check_book(const Json& written, bool is_new) {
	Checker check;
	if (!check.object(&written, {})) return { {}, check.take_issues() };
	Json book = Json::object();
	const auto nullable = [&](const char* key, const auto& read) {
		if (const Json* value = written.find(key)) book.set(key, value->is_null() ? Json() : read(value, Path{ key }));
	};
	const auto short_text = [&](const char* key, std::size_t max) {
		nullable(key, [&](const Json* value, const Path& path) { return check.text(value, path, { .max = max }); });
	};
	const auto list = [&](const char* key, std::size_t max) {
		if (const Json* value = written.find(key)) book.set(key, text_list(check, value, { key }, { .min = 1, .max = max }));
	};
	short_text("isbn13", 20);
	short_text("asin", 20);
	if (const Json* title = written.find("title"); is_new || title) book.set("title", check.text(title, { "title" }, { .min = 1, .max = 300 }));
	list("authors", 120);
	short_text("publisher", 120);
	short_text("series", 200);
	short_text("publishedOn", 20);
	nullable("rating", [&](const Json* value, const Path& path) { return check.integer(value, path, 1, 5); });
	nullable("review", [&](const Json* value, const Path& path) { return check.text(value, path, { .max = 4000, .is_trimmed = false }); });
	list("tags", 40);
	short_text("readOn", 20);
	nullable("coverUrl", [&](const Json* value, const Path& path) { return web_address(check, value, path); });
	if (const Json* source = written.find("source"); is_new && source) {
		book.set("source", check.choice(source, { "source" }, { "google_books", "openbd", "ndl", "rakuten", "manual", "import", "llm_inferred" }));
	}
	return { std::move(book), check.take_issues() };
}

}

CheckedBook check_new_book(const Json& written) {
	return check_book(written, true);
}

CheckedBook check_book_patch(const Json& written) {
	return check_book(written, false);
}

}
