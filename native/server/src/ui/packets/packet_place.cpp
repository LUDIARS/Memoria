// Domain: web-frontend
#include "ui/packets/packet_place.hpp"

#include <utility>

#include "ui/address.hpp"

namespace memoria::server::ui::packet_screen {

PacketPlace PacketPlace::of(const Visit& visit) {
	PacketPlace place{
		.view = visit.query("view"), .adapter = visit.query("adapter"), .minutes = visit.query("minutes"), .search = visit.query("q"), .only = visit.query("only"), .live = visit.query("live"), .opened = visit.query("open"),
	};
	if (place.view != "in" && place.view != "apps") place.view = "out";
	return place;
}

std::string PacketPlace::address() const {
	return ui::address(kPath, { { "view", view == "out" ? "" : view }, { "adapter", adapter }, { "minutes", minutes }, { "q", search }, { "only", only }, { "live", live }, { "open", opened } });
}

PacketPlace PacketPlace::with_view(std::string next) const {
	PacketPlace out = *this;
	if (shows_processes() != (next == "apps")) out.minutes.clear();
	out.view = std::move(next);
	out.opened.clear();
	return out;
}

PacketPlace PacketPlace::with_opened(std::string key) const {
	PacketPlace out = *this;
	out.opened = std::move(key);
	return out;
}

PacketPlace PacketPlace::with_live(bool is_on) const {
	PacketPlace out = *this;
	out.live = is_on ? "1" : "";
	return out;
}

}
