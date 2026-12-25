// Domain: web-frontend
#include "ui/routes.hpp"

#include <memory>
#include <utility>

#include "ui/ai/screens.hpp"
#include "ui/apps/screens.hpp"
#include "ui/bookmarks/screens.hpp"
#include "ui/books/screens.hpp"
#include "ui/clever_search/screens.hpp"
#include "ui/dev_throughput/screens.hpp"
#include "ui/diary/screens.hpp"
#include "ui/dictionary/screens.hpp"
#include "ui/dig/screens.hpp"
#include "ui/domains/screens.hpp"
#include "ui/endpoints/screens.hpp"
#include "ui/entry_screens.hpp"
#include "ui/gifts/screens.hpp"
#include "ui/goals/screens.hpp"
#include "ui/late_answers.hpp"
#include "ui/llm_usage/screens.hpp"
#include "ui/meals/screens.hpp"
#include "ui/notes/screens.hpp"
#include "ui/packets/screens.hpp"
#include "ui/projects/screens.hpp"
#include "ui/queue/screens.hpp"
#include "ui/rss/screens.hpp"
#include "ui/screens.hpp"
#include "ui/settings/notice_screens.hpp"
#include "ui/settings/screens.hpp"
#include "ui/shopping/screens.hpp"
#include "ui/site_files.hpp"
#include "ui/spending/screens.hpp"
#include "ui/tasks/screens.hpp"
#include "ui/tracks/screens.hpp"
#include "ui/transit/screens.hpp"
#include "ui/trends/screens.hpp"
#include "ui/tutorial/screens.hpp"
#include "ui/weather/screens.hpp"
#include "ui/words/screens.hpp"
#include "ui/worklog/screens.hpp"
#include "ui/workplace/screens.hpp"

namespace memoria::server::ui {

http::Routes routes(std::shared_ptr<const Api> api, chains::Ledger& ledger, const std::filesystem::path& files_dir, const portus::Logger& log) {
	http::Routes table = file_routes(files_dir, log);
	const auto late = std::make_shared<LateAnswers>(ledger);
	table.emplace_back("GET", kLatePath, [late](portus::RequestContext& ctx) { return late->take(ctx); });
	Screens screens(std::move(api), late);
	//G1
	add_bookmark_screens(screens);
	add_word_screens(screens);
	add_note_screens(screens);
	add_notice_settings_screens(screens);

	//G2
	add_dig_screens(screens);
	add_dictionary_screens(screens);
	add_domain_screens(screens);
	add_clever_search_screens(screens);
	add_queue_screens(screens);

	//G3
	add_diary_screens(screens);
	add_trend_screens(screens);
	add_goal_screens(screens);

	//G4
	add_meal_screens(screens);
	add_track_screens(screens);

	//G5
	add_workplace_screens(screens);
	add_app_screens(screens);
	add_endpoint_screens(screens);
	add_weather_screens(screens);
	add_project_screens(screens);
	add_transit_screens(screens);
	add_task_screens(screens);

	//G6
	add_worklog_screens(screens);
	add_spending_screens(screens);
	add_dev_throughput_screens(screens);
	add_llm_usage_screens(screens);
	add_book_screens(screens);

	//G7
	add_ai_screens(screens);
	add_rss_screens(screens);
	add_shopping_screens(screens);

	//G8
	add_settings_screens(screens);
	add_tutorial_screens(screens);
	add_packet_screens(screens);
	add_gift_screens(screens);

	add_entry_screens(screens);		///ui/ の下の残りを全部受けるので、最後に置く
	http::append(table, screens.take());
	return table;
}

}
