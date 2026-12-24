#include "ui/routes.hpp"

#include <algorithm>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <memoria/shared/path_text.hpp>
#include <portus/http_static.hpp>

#include "http/reply.hpp"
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

namespace {

constexpr std::size_t kMaxFileBytes = 4 * 1024 * 1024;
constexpr const char* kFolder = "ui/assets/";		//番地と、実行ファイルの隣の置き場の両方

http::Routes file_routes(const std::filesystem::path& files_dir, const portus::Logger& log) {
	portus::StaticFilesOptions options;
	options.root = files_dir;
	options.max_file_bytes = kMaxFileBytes;
	std::error_code error;
	for (const auto& entry : std::filesystem::directory_iterator(files_dir / kFolder, error)) {
		const std::string name = kFolder + shared::utf8_from_path(entry.path().filename());
		//中身は要求のたびに読む。古い画面の部品を掴ませない
		if (entry.is_regular_file(error) && portus::static_content_type(name)) options.files.push_back({ name, { { "cache-control", "no-cache, must-revalidate" } } });
	}
	if (options.files.empty()) {
		log.warn("the UI files are missing next to the program (ui/assets/). The pages under /ui/ will have no styles");
		return {};
	}
	return portus::static_file_routes(options);
}

}

http::Routes routes(std::shared_ptr<const Api> api, const std::filesystem::path& files_dir, const portus::Logger& log) {
	http::Routes table = file_routes(files_dir, log);
	Screens screens(std::move(api));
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

	add_entry_screens(screens);		//まだ無いタブも受けるので、最後に置く
	http::append(table, screens.take());
	return table;
}

}
