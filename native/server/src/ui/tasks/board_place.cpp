// Domain: web-frontend
#include "ui/tasks/board_place.hpp"

#include <algorithm>
#include <cstddef>
#include <string_view>
#include <utility>

#include <lapilli/url.hpp>

#include "ui/address.hpp"

namespace memoria::server::ui::task_screen {

namespace {

constexpr std::string_view kDone = "done";
constexpr std::string_view kYes = "1";

template <class Query>
BoardPlace place_of(const Query& query) {
	return { .shows_done = query("menu") == kDone, .is_uncategorized = query("none") == kYes, .category = query("category"), .opened = query("open") };
}

}

BoardPlace BoardPlace::read(const Visit& visit) {
	return place_of([&](std::string_view name) { return visit.query(name); });
}

BoardPlace BoardPlace::read_opened(const Visit& visit) {
	const std::string address = visit.opened_from(kBoard);
	if (!address.starts_with(kFront)) return {};
	const lapilli::url::QueryList items = lapilli::url::parse_query(std::string_view(address).substr(std::min(address.find('?'), address.size())));
	return place_of([&](std::string_view name) { return lapilli::url::query_get(items, name).value_or(""); });
}

std::string BoardPlace::address() const {
	return ui::address(kBoard, { { "menu", shows_done ? kDone : "" }, { "category", category }, { "none", is_uncategorized ? kYes : "" }, { "open", opened } });
}

BoardPlace BoardPlace::with_done(bool is_done) const {
	BoardPlace place = *this;
	place.shows_done = is_done;
	return place;
}

BoardPlace BoardPlace::with_category(std::string name) const {
	BoardPlace place = *this;
	place.category = std::move(name);
	place.is_uncategorized = false;
	return place;
}

BoardPlace BoardPlace::with_uncategorized() const {
	BoardPlace place = with_category("");
	place.is_uncategorized = true;
	return place;
}

BoardPlace BoardPlace::with_opened(std::string id) const {
	BoardPlace place = *this;
	place.opened = std::move(id);
	return place;
}

}
