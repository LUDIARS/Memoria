// Domain: web-frontend
#include "ui/goals/screens.hpp"

#include <cstddef>
#include <string>

#include "ui/address.hpp"
#include "ui/format.hpp"
#include "ui/goals/own_goals_view.hpp"
#include "ui/goals/roadmap_view.hpp"

namespace memoria::server::ui {

using portus::Reply;

namespace {

using namespace goal_screen;

std::string month_of(const Visit& visit) {
	constexpr std::size_t kMonthLength = 7;
	const std::string month = visit.query("month");
	return month.empty() ? today().substr(0, kMonthLength) : month;
}

Reply show_page(const Visit& visit, const Html& body) {
	return visit.show({ .tab = "goals", .body = body, .styles = { "goals.css" } });
}

Reply show(Visit& visit) {
	const std::string month = month_of(visit);
	return show_page(visit, html(R"(<div class="toolbar"><span>目標の進み</span><span class="grow"></span><a class="button ghost" href="{}">↻ 更新</a></div><div id="goals">{}{}<div id="own-goals" data-load="{}"></div></div>)",
		Link(address(kPath, { { "month", month } })), public_goals_view(visit), roadmap_view(visit, month), address(kOwnGoalsPath, { { "month", month } })));
}

Reply show_own(Visit& visit) {
	return show_page(visit, own_goals_view(visit, month_of(visit)));
}

}

void add_goal_screens(Screens& screens) {
	screens.show(kPath, show);
	screens.show(kOwnGoalsPath, show_own);
}

}
