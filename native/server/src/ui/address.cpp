// Domain: web-frontend
#include "ui/address.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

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

std::string with_query(std::string_view address, std::string_view name, std::string_view value) {
	const std::size_t mark = std::min(address.find('?'), address.size());
	lapilli::url::QueryList items = lapilli::url::parse_query(address.substr(mark));
	std::erase_if(items, [name](const auto& item) { return item.first == name; });
	items.emplace_back(name, value);
	return std::string(address.substr(0, mark)) + "?" + lapilli::url::serialize_query(items);
}

std::string without_query(std::string_view address, std::string_view name) {
	const std::size_t mark = std::min(address.find('?'), address.size());
	lapilli::url::QueryList items = lapilli::url::parse_query(address.substr(mark));
	std::erase_if(items, [name](const auto& item) { return item.first == name; });
	return std::string(address.substr(0, mark)) + (items.empty() ? "" : "?" + lapilli::url::serialize_query(items));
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
