// Domain: furusato-gifts
#include "furusato/records.hpp"

#include <span>
#include <utility>
#include <vector>

#include <portus/util.hpp>

#include "db/json_row.hpp"

namespace memoria::server::furusato {

using portus::Json;

namespace {

constexpr const char* kGiftColumns[] = {
	"year", "municipality", "product_name", "category", "amount_yen", "donated_at", "expected_ship_start", "expected_ship_end", "arrived_at", "source_url", "image_url", "memo",
};
constexpr const char* kBookmarkColumns[] = { "site", "municipality", "product_name", "amount_yen", "url", "image_url", "category", "memo" };
constexpr const char* kBookmarkEdits[] = { "status", "memo", "converted_gift_id" };

std::string now_text() {
	return portus::iso_time(portus::now_ms());
}

//values の columns の列と、at_columns (作った・直した時刻) に今の時刻を入れる。戻り値は新しい番号
double insert_row(db::Database& db, const std::string& table, std::span<const char* const> columns, const Json& values, std::span<const char* const> at_columns) {
	std::string names;
	std::string marks;
	std::vector<Json> bound;
	const auto add = [&](const char* column, Json value) {
		names += (names.empty() ? "" : ", ") + std::string(column);
		marks += marks.empty() ? "?" : ", ?";
		bound.push_back(std::move(value));
	};
	for (const char* column : columns) add(column, values.at(column));
	const std::string now = now_text();
	for (const char* column : at_columns) add(column, now);
	return static_cast<double>(db::execute(db, ("INSERT INTO " + table + " (" + names + ") VALUES (" + marks + ")").c_str(), bound).last_insert_rowid);
}

//patch にある列だけを書き換える。1 つも無ければ何もしない
void update_row(db::Database& db, const std::string& table, std::span<const char* const> columns, const Json& patch, double id, bool has_updated_at) {
	std::string changes;
	std::vector<Json> bound;
	const auto add = [&](const char* column, Json value) {
		changes += (changes.empty() ? "" : ", ") + std::string(column) + " = ?";
		bound.push_back(std::move(value));
	};
	for (const char* column : columns) if (const Json* value = patch.find(column)) add(column, *value);
	if (bound.empty()) return;
	if (has_updated_at) add("updated_at", now_text());
	bound.emplace_back(id);
	db::execute(db, ("UPDATE " + table + " SET " + changes + " WHERE id = ?").c_str(), bound);
}

Json default_settings() {
	return Json::object({
		{ "id", 1 }, { "annual_income_yen", 0 }, { "marital_status", "single" }, { "dependents_general", 0 }, { "dependents_specific", 0 },
		{ "social_insurance_rate", 0.15 }, { "other_deductions_yen", 0 },
	});
}

}

Json load_settings(db::Database& db) {
	Json row = db::select_one(db, "SELECT * FROM plugin_furusato_nozei_settings WHERE id = 1");
	return row.is_null() ? save_settings(db, Json::object()) : row;
}

Json save_settings(db::Database& db, const Json& patch) {
	Json next = db::select_one(db, "SELECT * FROM plugin_furusato_nozei_settings WHERE id = 1");
	if (next.is_null()) next = default_settings();
	for (const auto& [key, value] : patch.members()) next.set(key, value);
	next.set("updated_at", now_text());
	db::execute(db, R"sql(INSERT OR REPLACE INTO plugin_furusato_nozei_settings
       (id, annual_income_yen, marital_status, dependents_general, dependents_specific, social_insurance_rate, other_deductions_yen, updated_at)
     VALUES (1, ?, ?, ?, ?, ?, ?, ?))sql", {
		next.at("annual_income_yen"), next.at("marital_status"), next.at("dependents_general"), next.at("dependents_specific"),
		next.at("social_insurance_rate"), next.at("other_deductions_yen"), next.at("updated_at"),
	});
	return next;
}

Json list_gifts(db::Database& db, std::optional<double> year) {
	if (year) return db::select_all(db, "SELECT * FROM plugin_furusato_nozei_gifts WHERE year = ? ORDER BY donated_at DESC, created_at DESC", { *year });
	return db::select_all(db, "SELECT * FROM plugin_furusato_nozei_gifts ORDER BY year DESC, donated_at DESC, created_at DESC");
}

Json find_gift(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM plugin_furusato_nozei_gifts WHERE id = ?", { id });
}

Json insert_gift(db::Database& db, const Json& gift) {
	constexpr const char* kTimes[] = { "created_at", "updated_at" };
	return find_gift(db, insert_row(db, "plugin_furusato_nozei_gifts", kGiftColumns, gift, kTimes));
}

Json update_gift(db::Database& db, double id, const Json& patch) {
	update_row(db, "plugin_furusato_nozei_gifts", kGiftColumns, patch, id, true);
	return find_gift(db, id);
}

void delete_gift(db::Database& db, double id) {
	db::execute(db, "DELETE FROM plugin_furusato_nozei_gifts WHERE id = ?", { id });
}

double donated_in(db::Database& db, double year) {
	return db::select_one(db, "SELECT SUM(amount_yen) AS total FROM plugin_furusato_nozei_gifts WHERE year = ?", { year }).at("total").as_number();
}

Json years_with_gifts(db::Database& db) {
	Json years = Json::array();
	const Json rows = db::select_all(db, "SELECT DISTINCT year FROM plugin_furusato_nozei_gifts ORDER BY year DESC");
	for (const Json& row : rows.items()) years.push_back(row.at("year"));
	return years;
}

Json list_bookmarks(db::Database& db, const std::optional<std::string>& status) {
	if (status) return db::select_all(db, "SELECT * FROM plugin_furusato_nozei_bookmarks WHERE status = ? ORDER BY created_at DESC", { *status });
	return db::select_all(db, "SELECT * FROM plugin_furusato_nozei_bookmarks ORDER BY created_at DESC");
}

Json find_bookmark(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM plugin_furusato_nozei_bookmarks WHERE id = ?", { id });
}

Json insert_bookmark(db::Database& db, const Json& bookmark) {
	constexpr const char* kTimes[] = { "created_at" };		//status は表の既定で 'watching' になる
	Json watching = db::select_one(db, "SELECT * FROM plugin_furusato_nozei_bookmarks WHERE url = ? AND status = 'watching'", { bookmark.at("url") });
	if (!watching.is_null()) return watching;
	return find_bookmark(db, insert_row(db, "plugin_furusato_nozei_bookmarks", kBookmarkColumns, bookmark, kTimes));
}

Json update_bookmark(db::Database& db, double id, const Json& patch) {
	update_row(db, "plugin_furusato_nozei_bookmarks", kBookmarkEdits, patch, id, false);
	return find_bookmark(db, id);
}

void delete_bookmark(db::Database& db, double id) {
	db::execute(db, "DELETE FROM plugin_furusato_nozei_bookmarks WHERE id = ?", { id });
}

Json save_suggestion(db::Database& db, double year, const std::string& body) {
	const auto id = db::execute(db, "INSERT INTO plugin_furusato_nozei_suggestions (year, body_md, created_at) VALUES (?, ?, ?)", { year, body, now_text() }).last_insert_rowid;
	return db::select_one(db, "SELECT * FROM plugin_furusato_nozei_suggestions WHERE id = ?", { id });
}

Json latest_suggestion(db::Database& db, double year) {
	return db::select_one(db, "SELECT * FROM plugin_furusato_nozei_suggestions WHERE year = ? ORDER BY created_at DESC LIMIT 1", { year });
}

}
