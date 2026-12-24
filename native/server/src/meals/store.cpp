// Domain: environment-sensing
#include "meals/store.hpp"

namespace memoria::server::meals {

using portus::Json;

namespace {

Json or_null(const auto& value) {
	return value ? Json(*value) : Json();
}

std::string conditions(const Period& period, std::vector<Json>& values) {
	std::string out;
	const auto add = [&](const std::optional<std::string>& at, const char* condition) {
		if (!at) return;
		out += (out.empty() ? " WHERE " : " AND ") + std::string(condition);
		values.emplace_back(*at);
	};
	add(period.from, "eaten_at >= ?");
	add(period.to, "eaten_at <= ?");
	return out;
}

}

std::int64_t insert(db::Database& db, const NewMeal& meal) {
	return db::execute(db, R"sql(
		INSERT INTO meals (photo_path, eaten_at, eaten_at_source, lat, lon, location_label, location_source, description, calories, ai_status, user_note)
		VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?))sql", {
		meal.photo_path, meal.eaten_at, meal.eaten_at_source,
		or_null(meal.location.lat), or_null(meal.location.lon), or_null(meal.location.label), meal.location.source,
		or_null(meal.description), or_null(meal.calories), meal.ai_status, or_null(meal.user_note),
	}).last_insert_rowid;
}

Json find(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM meals WHERE id = ?", { id });
}

Json list(db::Database& db, const Period& period, double limit, double offset) {
	std::vector<Json> values;
	const std::string sql = "SELECT * FROM meals" + conditions(period, values) + " ORDER BY eaten_at DESC LIMIT ? OFFSET ?";
	values.emplace_back(limit);
	values.emplace_back(offset);
	return db::select_all(db, sql.c_str(), values);
}

std::int64_t count(db::Database& db, const Period& period) {
	std::vector<Json> values;
	const std::string sql = "SELECT COUNT(*) AS c FROM meals" + conditions(period, values);
	return static_cast<std::int64_t>(db::select_one(db, sql.c_str(), values).at("c").as_number());
}

void update(db::Database& db, double id, const Json& changes) {
	if (changes.members().empty()) return;
	std::string sql = "UPDATE meals SET ";
	std::vector<Json> values;
	for (const auto& [column, value] : changes.members()) {
		sql += column + " = ?, ";
		values.push_back(value);
	}
	sql += "updated_at = datetime('now') WHERE id = ?";
	values.emplace_back(id);
	db::execute(db, sql.c_str(), values);
}

void remove(db::Database& db, double id) {
	db::execute(db, "DELETE FROM meals WHERE id = ?", { id });
}

std::vector<double> list_unanalyzed(db::Database& db) {
	std::vector<double> ids;
	const Json rows = db::select_all(db, "SELECT id FROM meals WHERE ai_status = 'pending' AND photo_path <> '' ORDER BY id ASC LIMIT 50");
	for (const Json& row : rows.items()) ids.push_back(row.at("id").as_number());
	return ids;
}

}
