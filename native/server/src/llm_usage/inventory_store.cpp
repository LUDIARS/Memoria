// Domain: llm-observatory
#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "llm_usage/inventory.hpp"
#include "llm_usage/jst_calendar.hpp"

namespace memoria::server::llm_usage {

using portus::Json;

namespace {

Json metric(const Json& row, const Json* previous, const char* name) {
	const Json& value = row.at(name);
	const Json before = previous ? previous->at(name) : Json();
	const bool can_compare = value.is_number() && before.is_number();
	return Json::object({ { "value", value.is_number() ? value : Json() }, { "delta", can_compare ? Json(value.as_number() - before.as_number()) : Json() } });
}

//画面に出してよい項目だけ。壊れた古い行があっても、全体は止めない
Json local_llms_view(const std::string& written) {
	Json parsed;
	try {
		parsed = Json::parse(written);
	} catch (const portus::JsonError&) {
		return Json::array();
	}
	Json out = Json::array();
	for (const Json& runtime : parsed.items()) {
		if (!runtime.is_object() && !runtime.is_array()) continue;
		Json models = Json::array();
		for (const Json& model : runtime.at("models").items()) {
			if (const Json& id = model.at("id"); id.is_string()) models.push_back(Json::object({ { "id", id } }));
		}
		out.push_back(Json::object({ { "configuredModel", runtime.at("configuredModel").as_string() }, { "available", runtime.at("available").as_bool() }, { "models", std::move(models) } }));
	}
	return out;
}

}

void save_inventory(db::Database& db, const InventorySnapshot& snapshot) {
	Json errors = Json::array();
	for (const std::string& error : snapshot.source_errors) errors.push_back(error);
	db::execute(db, R"sql(INSERT INTO llm_inventory_snapshots (
      snapshot_date, captured_at, skill_count, memory_count, genius_card_count, judgment_log_count, local_llms_json, source_errors_json
    ) VALUES (?, ?, ?, ?, ?, ?, ?, ?)
    ON CONFLICT(snapshot_date) DO UPDATE SET
      captured_at=excluded.captured_at, skill_count=excluded.skill_count,
      memory_count=excluded.memory_count, genius_card_count=excluded.genius_card_count,
      judgment_log_count=excluded.judgment_log_count,
      local_llms_json=excluded.local_llms_json, source_errors_json=excluded.source_errors_json)sql",
		{ jst_date(js::parse_date(snapshot.captured_at).value()), snapshot.captured_at, snapshot.skill_count, snapshot.memory_count,
			snapshot.genius_card_count ? Json(*snapshot.genius_card_count) : Json(), snapshot.judgment_log_count, snapshot.local_llms.dump(), errors.dump() });
}

Json inventory_history(db::Database& db) {
	const Json rows = db::select_all(db, R"sql(SELECT snapshot_date, captured_at, skill_count, memory_count, genius_card_count, judgment_log_count, local_llms_json
    FROM llm_inventory_snapshots ORDER BY snapshot_date DESC LIMIT 90)sql");
	Json out = Json::array();
	for (std::size_t i = 0; i < rows.items().size(); ++i) {
		const Json& row = rows.items()[i];
		const Json* const previous = i + 1 < rows.items().size() ? &rows.items()[i + 1] : nullptr;
		out.push_back(Json::object({
			{ "date", row.at("snapshot_date") }, { "captured_at", row.at("captured_at") }, { "skills", metric(row, previous, "skill_count") }, { "memories", metric(row, previous, "memory_count") },
			{ "genius_cards", metric(row, previous, "genius_card_count") }, { "judgment_logs", metric(row, previous, "judgment_log_count") },
			{ "local_llms", local_llms_view(row.at("local_llms_json").as_string()) },
		}));
	}
	return out;
}

}
