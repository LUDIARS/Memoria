// Domain: web-frontend
#include "ui/dig/dig_place.hpp"

#include <utility>

#include "ui/address.hpp"

namespace memoria::server::ui::dig_screen {

DigPlace DigPlace::read(const Visit& visit) {
	return {
		.theme = visit.query("theme"), .opened = visit.query("open"), .cloud = visit.query("cloud"), .engine = visit.query("engine"),
		.parent_cloud = visit.query("parent"), .parent_word = visit.query("via"), .shows_dropped = visit.query("dropped") == "1",
	};
}

std::string DigPlace::address(std::string_view action) const {
	return ui::address(std::string(kPath) + std::string(action), {
		{ "theme", theme }, { "open", opened }, { "cloud", cloud }, { "engine", engine }, { "parent", parent_cloud }, { "via", parent_word }, { "dropped", shows_dropped ? "1" : "" },
	});
}

DigPlace DigPlace::with_theme(std::string name) const {
	DigPlace place = with_opened("");
	place.theme = std::move(name);
	return place;
}

DigPlace DigPlace::with_opened(std::string id) const {
	DigPlace place = *this;
	place.opened = std::move(id);
	return place;
}

DigPlace DigPlace::with_cloud(std::string id) const {
	DigPlace place = *this;
	place.cloud = std::move(id);
	place.shows_dropped = false;
	return place;
}

DigPlace DigPlace::with_dropped(bool is_shown) const {
	DigPlace place = *this;
	place.shows_dropped = is_shown;
	return place;
}

}
