// Domain: feed-ingestion
#include "page_metadata/sent_page.hpp"

#include <optional>
#include <stdexcept>

#include "html/open_graph.hpp"
#include "net/web_url.hpp"
#include "page_metadata/store.hpp"

namespace memoria::server::page_metadata {

namespace {

std::optional<std::string> unless_empty(const std::string& text) {
	return text.empty() ? std::nullopt : std::optional(text);
}

}

void remember_sent_page(db::SharedDatabase& database, const std::string& url, const std::string& title, const std::string& html) {
	const std::optional<net::WebUrl> base = net::parse_web_url(url);
	if (!base) throw std::invalid_argument("Invalid URL");
	const html::OpenGraph page = html::read_open_graph(html, *base);
	Patch patch;
	patch.title = unless_empty(page.title.empty() ? title : page.title);
	patch.og_title = unless_empty(page.title);
	patch.og_description = unless_empty(page.description);
	patch.og_image = page.image;
	patch.og_type = page.type;
	patch.status = "extension-scraped";
	database.with([&](db::Database& db) {
		insert_pending(db, url);
		update(db, url, patch);
	});
}

}
