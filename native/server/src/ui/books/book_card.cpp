// Domain: web-frontend
#include "ui/books/book_card.hpp"

#include <string>

#include "ui/links.hpp"

namespace memoria::server::ui::book_screen {

using portus::Json;

namespace {

std::string author_text(const Json& authors) {
	std::string out;
	for (const Json& author : authors.items()) out += (out.empty() ? "" : ", ") + author.as_string();
	return out.empty() ? "著者不明" : out;
}

}

Html book_card(std::string_view id, const Json& book, const Html& about, const Html& actions) {
	const Html cover = outside_image(book.at("coverUrl").as_string(), "");
	return html(R"(<li id="{}" class="book"><div class="book-cover">{}</div><div class="book-about"><h4>{}</h4><div class="muted">{}</div>{}<div class="actions">{}</div></div></li>)",
		id, cover.empty() ? html(R"(<span aria-hidden="true">{}</span>)", "📕") : cover, book.at("title").as_string(), author_text(book.at("authors")), about, actions);
}

}
