// Domain: web-frontend
#include "ui/spending/screens.hpp"

#include <string>

#include "ui/spending/day_view.hpp"
#include "ui/spending/spending_view.hpp"
#include "ui/spending/trend_view.hpp"
#include "ui/worklog/log_page.hpp"

namespace memoria::server::ui {

void add_spending_screens(Screens& screens) {
	using namespace spending_screen;
	const std::string path = kTrendPath;
	screens.show(worklog_screen::path_of("receipt"), show_receipts);
	screens.show(worklog_screen::path_of("card"), show_transactions);
	screens.show(path, show_trend);
	screens.act(path + "/fetch", fetch_records);
	screens.act(path + "/consent", change_consent);
	screens.act(path + "/advice", ask_advice);
}

}
