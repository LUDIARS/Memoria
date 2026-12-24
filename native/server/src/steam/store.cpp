// Domain: activity-tracking
#include "steam/store.hpp"

#include "db/json_row.hpp"

namespace memoria::server::steam {

using portus::Json;

namespace {

void upsert_cache(db::Database& db, double appid, const Json& name, const Json& header_image, const Json& type, const Json& short_desc, bool is_missing) {
	db::execute(db, R"sql(
		INSERT INTO steam_apps_cache (appid, name, header_image, type, short_desc, fetched_at, not_found)
		VALUES (?, ?, ?, ?, ?, datetime('now'), ?)
		ON CONFLICT(appid) DO UPDATE SET
			name = excluded.name, header_image = excluded.header_image, type = excluded.type,
			short_desc = excluded.short_desc, fetched_at = excluded.fetched_at, not_found = excluded.not_found)sql",
		{ appid, name, header_image, type, short_desc, is_missing ? 1 : 0 });
}

}

void add_snapshot(db::Database& db, const std::vector<PlayedGame>& games) {
	lapilli::sqlite::Transaction transaction(db);
	for (const PlayedGame& game : games) {
		db::execute(db, R"sql(
			INSERT INTO steam_activity (sampled_at, appid, name, playtime_2weeks_min, playtime_forever_min, img_icon_url)
			VALUES (datetime('now'), ?, ?, ?, ?, ?))sql",
			{ game.appid, game.name, game.playtime_2weeks_min, game.playtime_forever_min, game.img_icon_url });
	}
	transaction.commit();
}

Json latest_games(db::Database& db) {
	return db::select_all(db, R"sql(
		SELECT sa.appid,
		       COALESCE(NULLIF(c.name, ''), sa.name) AS name,
		       sa.playtime_2weeks_min,
		       sa.playtime_forever_min,
		       COALESCE(sa.img_icon_url, c.header_image) AS img_icon_url,
		       sa.sampled_at
		FROM steam_activity sa
		LEFT JOIN steam_apps_cache c ON c.appid = sa.appid
		WHERE sa.id IN (SELECT MAX(id) FROM steam_activity GROUP BY appid)
		ORDER BY COALESCE(sa.playtime_2weeks_min, 0) DESC, sa.sampled_at DESC
		LIMIT 50)sql");
}

std::vector<double> unresolved_appids(db::Database& db, double limit) {
	const Json rows = db::select_all(db, R"sql(
		SELECT DISTINCT sa.appid
		FROM steam_activity sa
		LEFT JOIN steam_apps_cache c ON c.appid = sa.appid
		WHERE c.appid IS NULL
		   OR (c.not_found = 1 AND julianday('now') - julianday(c.fetched_at) > 7)
		ORDER BY sa.id DESC
		LIMIT ?)sql", { limit });
	std::vector<double> appids;
	for (const Json& row : rows.items()) appids.push_back(row.at("appid").as_number());
	return appids;
}

void remember_app(db::Database& db, double appid, const StoreApp& app) {
	upsert_cache(db, appid, app.name, app.header_image, app.type, app.short_description, false);
	db::execute(db, "UPDATE steam_activity SET name = ? WHERE appid = ? AND name LIKE 'appid:%'", { app.name, appid });
}

void remember_missing(db::Database& db, double appid) {
	upsert_cache(db, appid, {}, {}, {}, {}, true);
}

}
