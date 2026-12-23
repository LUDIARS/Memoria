#include "jobs/requests.hpp"

#include <stdexcept>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::jobs {

using portus::Json;

namespace {

constexpr std::size_t kFoodTitleUnits = 40;

std::string number_text(double number) {
	return js::to_string(Json(number));
}

}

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
		.meal_vision = [&queues](double id) {
			queues.meal.enqueue(Json::object({ { "kind", "meal-vision" }, { "meal_id", id }, { "title", "meal #" + number_text(id) } }), not_ported("食事の写真の解析 (C6)"));
		},
		.meal_calorie = [&queues](double id, int, const std::string& food_name) {
			const std::string title = "kcal: " + js::slice_units(food_name, kFoodTitleUnits);
			queues.meal.enqueue(Json::object({ { "kind", "meal-calorie" }, { "meal_id", id }, { "title", title } }), not_ported("カロリーの推定 (C6)"));
		},
		.page_metadata = {},
		.domain = {},
		.application = {},
	};
}

}
