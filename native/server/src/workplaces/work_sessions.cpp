// Domain: location-and-presence
#include "workplaces/work_sessions.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include <lapilli/js_math.hpp>
#include <portus/util.hpp>

#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"
#include "workplaces/match.hpp"
#include "workplaces/store.hpp"

namespace memoria::server::workplaces {

using portus::Json;

namespace {

constexpr double kMinRadiusM = 20;
constexpr double kMaxRadiusM = 2000;
constexpr double kDefaultRadiusM = 50;
constexpr double kDefaultMaxSpeedKmh = 5;
constexpr double kMinItemMinutes = 60;
constexpr double kMinuteMs = 60'000;

struct Fix {
	std::string recorded_at;
	geo::Point at;
};

struct Session {
	const Json* place = nullptr;
	std::string started_at;
	std::string ended_at;
	std::size_t points = 1;
};

struct Rules {
	double radius_m = kDefaultRadiusM;
	double max_speed_mps = 0;		//これより速い点は通り過ぎただけ
};

Rules load_rules(db::Database& db) {
	const Json view = settings::privacy_view(settings::load(db));
	const auto number_or = [&](const char* name, double fallback) {
		const double chosen = view.at(name).as_number();
		return std::isnan(chosen) || chosen == 0 ? fallback : chosen;		//0 も既定になる (Node 版と同じ)
	};
	const double max_kmh = std::max(0.0, number_or("workplace_max_speed_kmh", kDefaultMaxSpeedKmh));
	return {
		std::clamp(number_or("workplace_match_radius_m", kDefaultRadiusM), kMinRadiusM, kMaxRadiusM),
		max_kmh > 0 ? max_kmh * 1000 / 3600 : std::numeric_limits<double>::infinity(),
	};
}

std::vector<Fix> fixes_of_day(db::Database& db, const std::string& date) {
	std::vector<Fix> out;
	db.prepare(R"sql(
		SELECT recorded_at, lat, lon
		FROM gps_locations
		WHERE user_id = 'me' AND date(recorded_at, 'localtime') = ?
		ORDER BY recorded_at ASC)sql")
		.bind_all(date).for_each([&](const auto& row) { out.push_back({ row.column_text(0), { row.column_double(1), row.column_double(2) } }); });
	return out;
}

//記録の時刻。"2026-01-02 03:04:05" の形は UTC。読めなければ 0
std::int64_t fix_time(const std::string& recorded_at) {
	if (recorded_at.find('T') != std::string::npos) return js::parse_date(recorded_at).value_or(0);
	return js::parse_date(recorded_at + "Z").value_or(0);
}

bool is_passing_by(const Fix& previous, const Fix& fix, double max_speed_mps) {
	const double seconds = static_cast<double>(fix_time(fix.recorded_at) - fix_time(previous.recorded_at)) / 1000;
	return seconds > 0 && geo::meters_between(fix.at, previous.at) / seconds > max_speed_mps;
}

std::vector<Session> find_sessions(const std::vector<Fix>& fixes, const Json& places, const Rules& rules) {
	std::vector<Session> sessions;
	std::optional<Session> current;
	for (std::size_t i = 0; i < fixes.size(); ++i) {
		const Fix& fix = fixes[i];
		const bool is_passing = i > 0 && is_passing_by(fixes[i - 1], fix, rules.max_speed_mps);
		const Json* place = is_passing ? nullptr : nearest_place(places, fix.at, rules.radius_m).place;
		if (current) {
			current->ended_at = fix.recorded_at;		//離れたと分かった点の時刻までを、いた時間に数える
			if (place == current->place) {
				++current->points;
				continue;
			}
			sessions.push_back(std::move(*current));
			current.reset();
		}
		if (place) current = Session{ place, fix.recorded_at, fix.recorded_at };
	}
	if (current) sessions.push_back(std::move(*current));
	return sessions;
}

//時刻が読めなければ NaN (応答では null)
double minutes_between(const std::string& from, const std::string& to) {
	const std::optional<std::int64_t> start = js::parse_date(from);
	const std::optional<std::int64_t> end = js::parse_date(to);
	if (!start || !end) return std::numeric_limits<double>::quiet_NaN();
	return std::max(lapilli::js_math::js_round(static_cast<double>(*end - *start) / kMinuteMs), 0.0);
}

bool is_home_name(const std::string& name) {
	return name.find("自宅") != std::string::npos || portus::to_lower(name).find("home") != std::string::npos;
}

Json activity_counts(db::Database& db, const Session& session) {
	Json counts = Json::object();
	db.prepare(R"sql(
		SELECT kind, COUNT(*) AS n
		FROM activity_events
		WHERE occurred_at >= ? AND occurred_at <= ?
		GROUP BY kind)sql")
		.bind_all(session.started_at, session.ended_at).for_each([&](const auto& row) { counts.set(row.column_text(0), row.column_int64(1)); });
	return counts;
}

Json describe(db::Database& db, const Session& session) {
	const std::string& name = session.place->at("name").as_string();
	const bool is_home = is_home_name(name);
	Json counts = activity_counts(db, session);
	const bool is_working = !is_home || !counts.members().empty();		//自宅では、活動の記録があるときだけ仕事とみなす
	return Json::object({
		{ "workplace_id", session.place->at("id") }, { "workplace_name", name }, { "workplace_address", session.place->at("address").as_string() },
		{ "started_at", session.started_at }, { "ended_at", session.ended_at }, { "duration_min", minutes_between(session.started_at, session.ended_at) },
		{ "points_count", session.points }, { "is_home", is_home }, { "is_working", is_working }, { "activity_counts", std::move(counts) },
	});
}

Json tally(const Json& sessions) {
	double home = 0;
	double elsewhere = 0;
	Json by_place = Json::object();
	for (const Json& session : sessions.items()) {
		const double minutes = session.at("duration_min").as_number();
		(session.at("is_home").as_bool() ? home : elsewhere) += minutes;
		const std::string& name = session.at("workplace_name").as_string();
		by_place.set(name, by_place.at(name).as_number() + minutes);
	}
	return Json::object({ { "home_minutes", home }, { "workplace_minutes", elsewhere }, { "by_workplace", std::move(by_place) } });
}

}

Json work_sessions(db::Database& db, const std::string& date) {
	const std::vector<Fix> fixes = fixes_of_day(db, date);
	const Json places = list(db);
	const bool has_position = std::ranges::any_of(places.items(), [](const Json& place) { return place.at("latitude").is_number() && place.at("longitude").is_number(); });
	if (fixes.empty() || !has_position) return Json::object({ { "date", date }, { "items", Json::array() } });

	Json sessions = Json::array();
	for (const Session& session : find_sessions(fixes, places, load_rules(db))) sessions.push_back(describe(db, session));
	Json items = Json::array();
	for (const Json& session : sessions.items()) {
		if (session.at("duration_min").as_number() >= kMinItemMinutes) items.push_back(session);
	}
	return Json::object({ { "date", date }, { "items", std::move(items) }, { "tallies", tally(sessions) } });
}

}
