#include "jobs/requests.hpp"

#include <stdexcept>

namespace memoria::server::jobs {

using portus::Json;

FifoQueue::Job not_ported(std::string_view what) {
	return [message = std::string(what) + " はまだ C++ 版に移していません"] { throw std::logic_error(message); };
}

Requests not_ported_requests(Queues& queues) {
	//見出しは Node 版と同じ形にしておく
	return {
		.summary = {},
		.word_cloud = {},
		.dig = {},
		.diary = [&queues](const std::string& date, const std::string&) {
			queues.diary.enqueue(Json::object({ { "kind", "diary_prepare" }, { "date", date }, { "title", "📅 " + date + " 集計" } }), not_ported("日記 (C5)"));
		},
		.weekly = [&queues](const std::string& week_start) {
			queues.weekly.enqueue(Json::object({ { "kind", "weekly" }, { "weekStart", week_start }, { "title", week_start } }), not_ported("週報 (C5)"));
		},
		.meal_vision = {},
		.meal_calorie = {},
		.page_metadata = {},
		.domain = {},
		.application = {},
	};
}

}
