// Domain: web-frontend
#include "ui/bookmarks/list_place.hpp"

#include <charconv>
#include <utility>

#include "ui/address.hpp"

namespace memoria::server::ui::bookmark_screen {

namespace {

std::size_t count_of(const std::string& text) {
	std::size_t value = 0;
	const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
	return error == std::errc{} && end == text.data() + text.size() ? value : 0;
}

std::string offset_text(std::size_t offset) {
	return offset > 0 ? std::to_string(offset) : "";
}

}

ListPlace ListPlace::read(const Visit& visit) {
	return { visit.query("category"), visit.query("sort"), visit.query("q"), count_of(visit.query("offset")), visit.query("open") };
}

std::string ListPlace::address() const {
	return ui::address(kPath, { { "category", category }, { "sort", sort }, { "q", search }, { "offset", offset_text(offset) }, { "open", opened } });
}

std::string ListPlace::api_address() const {
	return ui::address("/api/bookmarks", { { "category", category }, { "sort", sort }, { "q", search }, { "limit", std::to_string(kPageSize) }, { "offset", offset_text(offset) } });
}

ListPlace ListPlace::with_category(std::string name) const {
	ListPlace place = with_offset(0);
	place.category = std::move(name);
	return place;
}

ListPlace ListPlace::with_offset(std::size_t from) const {
	ListPlace place = *this;
	place.offset = from;
	return place;
}

ListPlace ListPlace::with_opened(std::string id) const {
	ListPlace place = *this;
	place.opened = std::move(id);
	return place;
}

}
