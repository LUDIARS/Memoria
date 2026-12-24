// Domain: web-frontend
#include "ui/trends/trend_card.hpp"

#include <cstddef>

#include "ui/address.hpp"

namespace memoria::server::ui::trend_screen {

using portus::Json;

Html card(std::string_view title, std::string_view note, const Html& body) {
	return html(R"(<section class="panel"><h3>{}</h3>{}{}</section>)", title, note.empty() ? Html() : html(R"(<p class="muted">{}</p>)", note), body);
}

Json trend_items(const Visit& visit, const char* name, const std::string& days) {
	return visit.get(address(std::string("/api/trends/") + name, { { "days", days } })).at("items");
}

std::string month_and_day(const Json& day) {
	constexpr std::size_t kYearLength = 5;		//"2026-"
	const std::string& date = day.at("date").as_string();
	return date.size() > kYearLength ? date.substr(kYearLength) : date;
}

}
