// Domain: activity-tracking
#include "activity/game_log.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

#include "db/json_row.hpp"
#include "js/coerce.hpp"

namespace memoria::server::activity {

using portus::Json;

namespace {

struct SteamDay {
	const Json* first;
	const Json* last;
};

//その日の控えの、最初と最後の「これまでに遊んだ時間」の差が、その日に遊んだ時間。
//差が無くても、この 2 週間に遊んでいれば時間なしで載せる
std::optional<Json> steam_entry(const SteamDay& day) {
	const Json& last = *day.last;
	const double played = last.at("playtime_forever_min").as_number() - day.first->at("playtime_forever_min").as_number();
	const double two_weeks = last.at("playtime_2weeks_min").as_number();
	if (played <= 0 && two_weeks <= 0) return std::nullopt;
	Json entry = Json::object({ { "source", "steam" }, { "occurred_at", last.at("sampled_at") }, { "title", last.at("name") } });
	std::string detail = "Steam (" + js::to_string(last.at("appid")) + ")";
	if (played > 0) entry.set("duration_min", played);
	else detail += " — 直近 2 週: " + js::to_string(two_weeks) + "分";
	entry.set("detail", detail);
	entry.set("appid", last.at("appid"));
	entry.set("img_icon_url", last.at("img_icon_url"));
	return entry;
}

void add_steam_games(db::Database& db, const std::string& date, std::vector<Json>& games) {
	//引いた名前があれば、控えの "appid:123" より先に使う
	const Json rows = db::select_all(db, R"sql(
		SELECT sa.sampled_at, sa.appid,
		       COALESCE(NULLIF(c.name, ''), sa.name) AS name,
		       sa.playtime_2weeks_min, sa.playtime_forever_min,
		       COALESCE(sa.img_icon_url, c.header_image) AS img_icon_url
		FROM steam_activity sa
		LEFT JOIN steam_apps_cache c ON c.appid = sa.appid
		WHERE date(sa.sampled_at, 'localtime') = ?
		ORDER BY sa.sampled_at ASC)sql", { date });
	std::vector<SteamDay> days;
	std::unordered_map<double, std::size_t> positions;		//番号 → days の位置
	for (const Json& row : rows.items()) {
		const auto [found, is_new] = positions.try_emplace(row.at("appid").as_number(), days.size());
		if (is_new) days.push_back({ &row, &row });
		else days[found->second].last = &row;
	}
	for (const SteamDay& day : days) {
		if (std::optional<Json> entry = steam_entry(day)) games.push_back(*std::move(entry));
	}
}

void add_played_apps(db::Database& db, const std::string& date, std::vector<Json>& games) {
	const Json rows = db::select_all(db, R"sql(
		SELECT s.process_name, SUM(s.sample_interval_sec) AS total_sec, MAX(s.sampled_at) AS last_at, a.name AS app_name
		FROM app_samples s
		JOIN applications a ON a.process_name = s.process_name
		WHERE date(s.sampled_at, 'localtime') = ? AND a.kind = 'game' AND a.status = 'done'
		GROUP BY s.process_name
		ORDER BY total_sec DESC)sql", { date });
	for (const Json& row : rows.items()) {
		games.push_back(Json::object({
			{ "source", "app" }, { "occurred_at", row.at("last_at") }, { "title", js::truthy(row.at("app_name")) ? row.at("app_name") : row.at("process_name") },
			{ "duration_min", std::floor(row.at("total_sec").as_number() / 60 + 0.5) }, { "detail", row.at("process_name") },
		}));
	}
}

}

Json games_on(db::Database& db, const std::string& date) {
	std::vector<Json> games;
	add_steam_games(db, date, games);
	add_played_apps(db, date, games);
	std::ranges::stable_sort(games, std::ranges::greater(), [](const Json& game) -> const std::string& { return game.at("occurred_at").as_string(); });
	return Json(std::move(games));
}

}
