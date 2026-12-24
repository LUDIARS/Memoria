// Domain: spending-log
#include "spending_log/store.hpp"

#include <algorithm>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "db/json_row.hpp"
#include "js/plain_order.hpp"
#include "spending_log/contract.hpp"
#include "spending_log/relay_consent.hpp"

namespace memoria::server::spending_log {

using portus::Json;

namespace {

constexpr const char* kUpsert = R"sql(
    INSERT INTO sensitive_spending_logs (
      id, privacy_class, retention_scope, llm_relay_scope, source_service, source_kind,
      occurred_on, occurred_at, amount, currency,
      place_name, google_place_id, google_maps_url, latitude, longitude, accuracy_m,
      payment_json, items_json, purchase_category,
      expense_planned, expense_rate, expense_rule_id,
      source_refs_json, source_updated_at, synced_at
    ) VALUES (?, ?, ?, ?, 'quaestor', ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
    ON CONFLICT(id) DO UPDATE SET
      privacy_class = excluded.privacy_class,
      retention_scope = excluded.retention_scope,
      llm_relay_scope = excluded.llm_relay_scope,
      source_kind = excluded.source_kind,
      occurred_on = excluded.occurred_on,
      occurred_at = excluded.occurred_at,
      amount = excluded.amount,
      currency = excluded.currency,
      place_name = excluded.place_name,
      google_place_id = excluded.google_place_id,
      google_maps_url = excluded.google_maps_url,
      latitude = excluded.latitude,
      longitude = excluded.longitude,
      accuracy_m = excluded.accuracy_m,
      payment_json = excluded.payment_json,
      items_json = excluded.items_json,
      purchase_category = excluded.purchase_category,
      expense_planned = excluded.expense_planned,
      expense_rate = excluded.expense_rate,
      expense_rule_id = excluded.expense_rule_id,
      source_refs_json = excluded.source_refs_json,
      source_updated_at = excluded.source_updated_at,
      synced_at = excluded.synced_at)sql";

Json planned_flag(const Json& planned) {
	return planned.is_null() ? Json() : Json(planned.as_bool() ? 1 : 0);
}

//kUpsert の ? の順
std::vector<Json> columns_of(const Json& record, const std::string& synced_at, bool has_consent) {
	const Json& place = record.at("place");
	const Json& location = place.at("location");
	const Json& expense = record.at("expense");
	return {
		record.at("id"), record.at("privacy_class"), record.at("retention_scope"), relay_scope(has_consent), record.at("source_kind"),
		record.at("date"), record.at("occurred_at"), record.at("amount"), record.at("currency"),
		place.at("name"), place.at("google_place_id"), place.at("google_maps_url"), location.at("latitude"), location.at("longitude"), location.at("accuracy_m"),
		record.at("payment").dump(), record.at("items").dump(), record.at("purchase_category"),
		planned_flag(expense.at("planned")), expense.at("rate"), expense.at("rule_id"),
		record.at("source_refs").dump(), record.at("source_updated_at"), synced_at,
	};
}

Json location_of(const Json& row) {
	if (row.at("latitude").is_null() || row.at("longitude").is_null()) return {};
	return Json::object({ { "latitude", row.at("latitude") }, { "longitude", row.at("longitude") }, { "accuracy_m", row.at("accuracy_m") } });
}

Json record_of(const Json& row) {
	const Json& planned = row.at("expense_planned");
	return check_stored_record(Json::object({
		{ "id", row.at("id") }, { "privacy_class", row.at("privacy_class") }, { "retention_scope", row.at("retention_scope") }, { "llm_relay_scope", row.at("llm_relay_scope") },
		{ "source_kind", row.at("source_kind") }, { "date", row.at("occurred_on") }, { "occurred_at", row.at("occurred_at") },
		{ "amount", row.at("amount") }, { "currency", row.at("currency") },
		{ "place", Json::object({ { "name", row.at("place_name") }, { "google_place_id", row.at("google_place_id") }, { "google_maps_url", row.at("google_maps_url") }, { "location", location_of(row) } }) },
		{ "payment", Json::parse(row.at("payment_json").as_string()) },
		{ "items", Json::parse(row.at("items_json").as_string()) },
		{ "purchase_category", row.at("purchase_category") },
		{ "expense", Json::object({ { "planned", planned.is_null() ? Json() : Json(planned.as_number() == 1) }, { "rate", row.at("expense_rate") }, { "rule_id", row.at("expense_rule_id") } }) },
		{ "source_refs", Json::parse(row.at("source_refs_json").as_string()) },
		{ "source_updated_at", row.at("source_updated_at") },
	}));
}

struct PlaceTotal {
	Json name;
	Json url;
	double amount = 0;
};

struct DayTotal {
	std::string date;
	std::string currency;
	double amount = 0;
	std::vector<PlaceTotal> places = {};		//見つけた順
	std::unordered_map<std::string, std::size_t> place_index = {};
};

std::string place_key(const Json& place) {
	if (place.at("google_maps_url").is_string()) return place.at("google_maps_url").as_string();
	return place.at("name").is_string() ? place.at("name").as_string() : "undetermined";
}

Json places_view(DayTotal& day) {
	std::ranges::stable_sort(day.places, std::ranges::greater{}, &PlaceTotal::amount);
	Json out = Json::array();
	for (const PlaceTotal& place : day.places) out.push_back(Json::object({ { "name", place.name }, { "google_maps_url", place.url }, { "amount", place.amount } }));
	return out;
}

}

Replaced replace_range(db::Database& db, const Json& exported, const std::string& synced_at, bool has_consent) {
	const Json& records = exported.at("records");
	std::unordered_set<std::string> incoming;
	for (const Json& record : records.items()) incoming.insert(record.at("id").as_string());
	lapilli::sqlite::Transaction transaction(db);
	Replaced result{ .written = records.items().size() };
	const Json existing = db::select_all(db, "SELECT id FROM sensitive_spending_logs WHERE source_service = 'quaestor' AND occurred_on >= ? AND occurred_on <= ?",
		{ exported.at("date_from"), exported.at("date_to") });
	for (const Json& row : existing.items()) {
		if (incoming.contains(row.at("id").as_string())) continue;
		result.removed += db::execute(db, "DELETE FROM sensitive_spending_logs WHERE id = ?", { row.at("id") }).changes;
	}
	for (const Json& record : records.items()) db::execute(db, kUpsert, columns_of(record, synced_at, has_consent));
	transaction.commit();
	return result;
}

Json list_records(db::Database& db, const Filter& filter) {
	std::string sql = "SELECT * FROM sensitive_spending_logs";
	std::vector<Json> values;
	const auto require = [&](const char* condition, const std::optional<std::string>& value) {
		if (!value) return;
		sql += std::string(values.empty() ? " WHERE " : " AND ") + condition;
		values.emplace_back(*value);
	};
	require("occurred_on >= ?", filter.date_from);
	require("occurred_on <= ?", filter.date_to);
	require("source_kind = ?", filter.source_kind);
	require("llm_relay_scope = ?", filter.relay_scope);
	sql += " ORDER BY occurred_on DESC, occurred_at DESC, id DESC";
	Json out = Json::array();
	const Json rows = db::select_all(db, sql.c_str(), values);
	for (const Json& row : rows.items()) out.push_back(record_of(row));
	return out;
}

Json summarize_days(const Json& records) {
	std::vector<DayTotal> days;
	std::map<std::pair<std::string, std::string>, std::size_t> day_index;
	for (const Json& record : records.items()) {
		const std::string& date = record.at("date").as_string();
		const std::string& currency = record.at("currency").as_string();
		const auto [found, is_new_day] = day_index.try_emplace({ date, currency }, days.size());
		if (is_new_day) days.push_back({ .date = date, .currency = currency });
		DayTotal& day = days[found->second];
		const Json& place = record.at("place");
		const double amount = record.at("amount").as_number();
		day.amount += amount;
		const auto [place_at, is_new_place] = day.place_index.try_emplace(place_key(place), day.places.size());
		if (is_new_place) day.places.push_back({ .name = place.at("name"), .url = place.at("google_maps_url") });
		day.places[place_at->second].amount += amount;
	}
	std::ranges::stable_sort(days, [](const DayTotal& a, const DayTotal& b) {
		return a.date != b.date ? a.date > b.date : js::compare_plain_text(a.currency, b.currency) < 0;
	});
	Json out = Json::array();
	for (DayTotal& day : days) out.push_back(Json::object({ { "date", day.date }, { "currency", day.currency }, { "total_amount", day.amount }, { "places", places_view(day) } }));
	return out;
}

std::int64_t apply_consent(db::Database& db, bool has_consent) {
	return db::execute(db, "UPDATE sensitive_spending_logs SET llm_relay_scope = ? WHERE llm_relay_scope = ?", { relay_scope(has_consent), relay_scope(!has_consent) }).changes;
}

}
