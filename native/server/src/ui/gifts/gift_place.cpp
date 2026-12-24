// Domain: web-frontend
#include "ui/gifts/gift_place.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

#include "ui/address.hpp"
#include "ui/format.hpp"

namespace memoria::server::ui::gift_screen {

namespace {

constexpr std::size_t kYearDigits = 4;
constexpr std::array<std::string_view, 4> kViews = { "gifts", "wishes", "advice", "income" };

bool is_year(std::string_view text) {
	return text.size() == kYearDigits && std::ranges::all_of(text, [](char c) { return c >= '0' && c <= '9'; });
}

}

GiftPlace GiftPlace::of(const Visit& visit) {
	const std::string view = visit.query("view");
	const std::string year = visit.query("year");
	return { std::ranges::find(kViews, std::string_view(view)) == kViews.end() ? std::string(kViews.front()) : view, is_year(year) ? year : this_year() };
}

std::string GiftPlace::address() const {
	return ui::address(kPath, { { "view", view == kViews.front() ? "" : view }, { "year", year == this_year() ? "" : year } });
}

std::string this_year() {
	return today().substr(0, kYearDigits);
}

}
