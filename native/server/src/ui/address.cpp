#include "ui/address.hpp"

#include <optional>
#include <utility>

#include <lapilli/url.hpp>

namespace memoria::server::ui {

std::string address(std::string path, std::initializer_list<QueryItem> query) {
	lapilli::url::QueryList kept;
	for (const auto& [name, value] : query) {
		if (!value.empty()) kept.emplace_back(name, value);
	}
	if (kept.empty()) return path;
	return std::move(path) + "?" + lapilli::url::serialize_query(kept);
}

std::string path_part(std::string_view value) {
	return lapilli::url::encode_uri_component(value);
}

std::string ui_address_in(std::string_view referer, std::string_view host) {
	const std::optional<lapilli::url::Url> page = lapilli::url::parse(referer);
	if (!page || page->host() != host || !page->pathname.starts_with("/ui/")) return "";
	return page->pathname + page->search;
}

}
