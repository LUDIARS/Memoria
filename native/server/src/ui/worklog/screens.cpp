// Domain: web-frontend
#include "ui/worklog/screens.hpp"

#include "ui/worklog/app_usage_view.hpp"
#include "ui/worklog/browsing_view.hpp"
#include "ui/worklog/day_views.hpp"
#include "ui/worklog/error_list.hpp"
#include "ui/worklog/log_page.hpp"
#include "ui/worklog/prompt_views.hpp"

namespace memoria::server::ui {

void add_worklog_screens(Screens& screens) {
	using namespace worklog_screen;
	screens.show(path_of("errors"), show_errors);
	screens.show(path_of("schedule"), show_server_events);
	screens.show(path_of("github"), show_commits);
	screens.show(path_of("claude"), show_claude);
	screens.show(path_of("gemini"), show_gemini);
	screens.act(path_of("gemini") + "/research", keep_research);
	screens.show(path_of("codex"), show_codex);
	screens.show(path_of("browsing"), show_browsing);
	screens.act(path_of("browsing") + "/register", register_domain);
	screens.show(path_of("dig"), show_digs);
	screens.show(path_of("activity"), show_app_usage);
	screens.act(path_of("activity") + "/steam/sample", sample_steam);
	screens.act(path_of("activity") + "/steam/names", resolve_steam_names);
	screens.show(path_of("games"), show_games);
}

}
