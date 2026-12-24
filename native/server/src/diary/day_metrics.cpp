// Domain: memo-and-diary
#include "diary/day_metrics.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>

#include "db/json_row.hpp"
#include "diary/activity_summary.hpp"
#include "diary/calorie_balance.hpp"
#include "diary/gps_summary.hpp"
#include "diary/meal_summary.hpp"
#include "diary/saved_things.hpp"
#include "diary/usage_summary.hpp"
#include "diary/visit_summary.hpp"
#include "settings/store.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kFirstPage = 10;
constexpr double kMinDowntimeMs = 5 * 60'000;		//これより短いものは、起動し直しただけとみなす

struct Downtimes {
	Json blocks = Json::array();
	double total_ms = 0;
};

//本体が止まっていた時間。その間の記録は抜けている
Downtimes downtimes_on(db::Database& db, const std::string& date) {
	const Json events = db::select_all(db, R"sql(
		SELECT * FROM server_events
		WHERE date(occurred_at, 'localtime') = ?
		   OR date(COALESCE(ended_at, occurred_at), 'localtime') = ?
		ORDER BY occurred_at ASC)sql", { date, date });
	Downtimes out;
	for (const Json& event : events.items()) {
		const double duration = event.at("duration_ms").as_number();
		if (event.at("type").as_string() != "downtime" || duration <= kMinDowntimeMs) continue;
		out.total_ms += duration;
		out.blocks.push_back(Json::object({ { "from", event.at("occurred_at") }, { "to", event.at("ended_at") }, { "duration_ms", duration } }));
	}
	return out;
}

Json dig_materials(const Json& digs, Lists lists) {
	const std::size_t count = lists == Lists::all ? digs.items().size() : std::min(digs.items().size(), kFirstPage);
	Json out = Json::array();
	for (std::size_t at = 0; at < count; ++at) out.push_back(dig_material(digs.items()[at]));
	return out;
}

}

Json aggregate_day(db::Database& db, const std::string& date, Lists lists) {
	VisitSummary visits = summarize_visits(db, date);
	Json bookmarks = bookmarks_on(db, date, lists == Lists::all ? std::nullopt : std::optional(ListPage{ .limit = static_cast<double>(kFirstPage), .offset = 0 }));
	const Json digs = digs_on(db, date);
	Downtimes downtimes = downtimes_on(db, date);
	Json gps = summarize_gps(gps_points_on(db, date));
	MealSummary meals = summarize_meals(db, date);
	const std::optional<double> intake = meals.total_calories.is_null() ? std::nullopt : std::optional(meals.total_calories.as_number());
	Json balance = calorie_balance(settings::load(db), intake, gps.at("distance_meters").as_number());
	Json activity = summarize_activity(db, date);
	const Json activity_events = activity.at("total");

	return Json::object({
		{ "date", date }, { "total_events", visits.total }, { "unique_domains", visits.unique_domains }, { "hourly_visits", std::move(visits.hourly) },
		{ "top_domains", std::move(visits.top_domains) }, { "active_hours", std::move(visits.active_hours) },
		{ "first_event_at", std::move(visits.first_at) }, { "last_event_at", std::move(visits.last_at) },
		{ "bookmarks", std::move(bookmarks) }, { "digs", dig_materials(digs, lists) }, { "digs_total", digs.items().size() },
		{ "downtimes", std::move(downtimes.blocks) }, { "total_downtime_ms", downtimes.total_ms }, { "gps", std::move(gps) },
		{ "meals", std::move(meals.meals) }, { "meals_total_calories", std::move(meals.total_calories) },
		{ "meals_nutrients", std::move(meals.nutrients) }, { "meals_pfc_label", std::move(meals.pfc_label) },
		{ "caloric_balance", std::move(balance) }, { "activity", std::move(activity) },
		{ "apps", summarize_apps(db, date) }, { "games", summarize_games(db, date) },
		{ "sources", Json::object({ { "visit_events", visits.events }, { "page_visits", visits.pages }, { "activity_events", activity_events } }) },
	});
}

}
