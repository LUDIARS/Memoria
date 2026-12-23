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
	//見出しは Node 版と同じ形にしておく (DB を引いて付ける題名は、移すときに入れる)
	return {
		.summary = [&queues](double id) {
			queues.summary.enqueue(Json::object({ { "kind", "summary" }, { "bookmarkId", id }, { "title", "id=" + number_text(id) }, { "url", "" } }), not_ported("要約 (C2)"));
		},
		.word_cloud = [&queues](double id, const std::string&, const std::string& label) {
			queues.word_cloud.enqueue(Json::object({ { "kind", "wordcloud" }, { "cloudId", id }, { "title", label } }), not_ported("ワードクラウド (C3)"));
		},
		.dig = [&queues](double id, const std::string& query, const std::string& search_engine, const std::optional<std::string>& theme) {
			const std::string title = theme && !theme->empty() ? "[" + *theme + "] " + query : query;
			queues.dig.enqueue(Json::object({ { "kind", "dig" }, { "sessionId", id }, { "title", title }, { "search_engine", search_engine } }), not_ported("ディグ (C3)"));
		},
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
		.page_metadata = [&queues](const std::string& url) {
			queues.page.enqueue(Json::object({ { "kind", "page" }, { "url", url }, { "title", url } }), not_ported("ページ情報の取得 (C2)"));
		},
		.domain = [&queues](const std::string& url) {
			queues.domain.enqueue(Json::object({ { "kind", "domain" }, { "domain", url }, { "title", url } }), not_ported("ドメインの分類 (C2)"));
		},
		.application = [&queues](const std::string& process_name, const std::vector<std::string>&) {
			queues.application.enqueue(Json::object({ { "kind", "application" }, { "processName", process_name }, { "title", process_name } }), not_ported("アプリの分類 (C2)"));
		},
	};
}

}
