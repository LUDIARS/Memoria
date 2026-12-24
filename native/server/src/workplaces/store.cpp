// Domain: location-and-presence
#include "workplaces/store.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "js/coerce.hpp"

namespace memoria::server::workplaces {

using portus::Json;

namespace {

constexpr double kMinRadiusM = 1;
constexpr double kMaxRadiusM = 50'000;

bool is_blank(const Json& value) {
	return value.is_null() || value == Json("");
}

Json number_or_null(const Json& value) {
	return is_blank(value) ? Json() : Json(js::to_number(value));
}

Json trimmed_or_null(const Json& value) {
	return value.is_string() ? Json(std::string(portus::ecma_trim(value.as_string()))) : Json();
}

Json new_radius(const Json& value) {
	if (is_blank(value)) return Json();
	const double radius = js::to_number(value);
	return std::clamp(std::isnan(radius) ? 0 : radius, kMinRadiusM, kMaxRadiusM);
}

struct Change {
	std::string column;
	Json value;
};

std::vector<Change> accepted_changes(const Json& body) {
	std::vector<Change> changes;
	if (const Json& name = body.at("name"); name.is_string()) changes.push_back({ "name", trimmed_or_null(name) });
	for (const char* column : { "address", "description", "url", "tags", "wifi_ssids" }) {
		if (const Json* value = body.find(column); value && (value->is_string() || value->is_null())) changes.push_back({ column, *value });
	}
	for (const char* column : { "latitude", "longitude" }) {
		if (const Json* value = body.find(column)) changes.push_back({ column, number_or_null(*value) });
	}
	for (const char* column : { "is_home", "shareable" }) {
		if (const Json& value = body.at(column); value.is_bool()) changes.push_back({ column, value.as_bool() ? 1 : 0 });
	}
	if (const Json* value = body.find("radius_m")) {
		const double radius = js::to_number(*value);
		if (is_blank(*value)) changes.push_back({ "radius_m", Json() });
		else if (std::isfinite(radius) && radius > 0) changes.push_back({ "radius_m", std::clamp(radius, kMinRadiusM, kMaxRadiusM) });
	}
	return changes;
}

}

Json list(db::Database& db, double limit, double offset) {
	return db::select_all(db, "SELECT * FROM work_locations ORDER BY created_at DESC LIMIT ? OFFSET ?", { limit, offset });
}

Json find(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM work_locations WHERE id = ?", { id });
}

std::int64_t insert(db::Database& db, const std::string& name, const Json& body) {
	const bool is_home = js::truthy(body.at("is_home"));
	lapilli::sqlite::Transaction tx(db);
	if (is_home) db.exec("UPDATE work_locations SET is_home = 0 WHERE is_home = 1");		//自宅は 1 つだけ
	const auto result = db::execute(db, R"sql(
		INSERT INTO work_locations
		  (name, address, latitude, longitude, description, url, tags, wifi_ssids, is_home, shareable, radius_m)
		VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?))sql", {
		name, trimmed_or_null(body.at("address")), number_or_null(body.at("latitude")), number_or_null(body.at("longitude")),
		trimmed_or_null(body.at("description")), trimmed_or_null(body.at("url")), trimmed_or_null(body.at("tags")), trimmed_or_null(body.at("wifi_ssids")),
		is_home ? 1 : 0, js::truthy(body.at("shareable")) ? 1 : 0, new_radius(body.at("radius_m")),
	});
	tx.commit();
	return result.last_insert_rowid;
}

void update(db::Database& db, double id, const Json& body) {
	std::vector<Change> changes = accepted_changes(body);
	if (changes.empty()) return;
	lapilli::sqlite::Transaction tx(db);
	if (body.at("is_home") == Json(true)) db::execute(db, "UPDATE work_locations SET is_home = 0 WHERE is_home = 1 AND id != ?", { id });
	std::string columns;
	std::vector<Json> values;
	for (Change& change : changes) {
		columns += change.column + " = ?, ";
		values.push_back(std::move(change.value));
	}
	values.emplace_back(id);
	db::execute(db, ("UPDATE work_locations SET " + columns + "updated_at = datetime('now') WHERE id = ?").c_str(), values);
	tx.commit();
}

void remove(db::Database& db, double id) {
	db::execute(db, "DELETE FROM work_locations WHERE id = ?", { id });
}

}
