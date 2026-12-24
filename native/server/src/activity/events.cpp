// Domain: activity-tracking
#include "activity/events.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"

namespace memoria::server::activity {

using portus::Json;

namespace {

constexpr std::array<std::string_view, 11> kListedKinds = {
	"git_commit", "claude_code_prompt", "gemini_prompt", "codex_prompt", "task_created", "task_done", "task_updated",
	"discord_message", "discord_presence", "discord_voice", "discord_reaction",
};
constexpr double kMaxPageSize = 1000;

Json with_metadata(const Json& rows) {
	Json out = Json::array();
	for (const Json& row : rows.items()) {
		Json item = row;
		item.set("metadata", db::parsed_or_null(row.at("metadata_json")));
		out.push_back(std::move(item));
	}
	return out;
}

}

Recorded record(db::Database& db, const NewEvent& event) {
	const std::optional<std::string> metadata = event.metadata ? std::optional(event.metadata->dump()) : std::nullopt;
	const auto result = db.prepare(R"sql(
		INSERT OR IGNORE INTO activity_events
			(kind, occurred_at, source, ref_id, content, metadata_json)
		VALUES (?, ?, ?, ?, ?, ?))sql")
		.bind_all(event.kind, event.occurred_at, event.source, event.ref_id, event.content, metadata).run();
	return { result.changes > 0, result.last_insert_rowid };
}

bool is_listed_kind(std::string_view kind) {
	return std::ranges::find(kListedKinds, kind) != kListedKinds.end();
}

Json recent(db::Database& db, const std::optional<std::string>& kind, double limit) {
	std::vector<Json> values;
	if (kind) values.emplace_back(*kind);
	values.emplace_back(limit);
	return with_metadata(db::select_all(db, (std::string(R"sql(
		SELECT id, kind, occurred_at, source, ref_id, content, metadata_json, ingested_at
		FROM activity_events)sql") + (kind ? " WHERE kind = ?" : "") + " ORDER BY occurred_at DESC LIMIT ?").c_str(), values));
}

Json page_on(db::Database& db, const std::string& date, const std::optional<std::string>& kind, double limit, double offset) {
	limit = std::clamp(limit, 1.0, kMaxPageSize);
	offset = std::max(0.0, offset);
	const std::string condition = std::string(" FROM activity_events WHERE date(occurred_at, 'localtime') = ?") + (kind ? " AND kind = ?" : "");
	std::vector<Json> values = { date };
	if (kind) values.emplace_back(*kind);
	const Json total = db::select_one(db, ("SELECT COUNT(*) AS n" + condition).c_str(), values);
	values.emplace_back(limit);
	values.emplace_back(offset);
	const Json rows = db::select_all(db, ("SELECT id, kind, occurred_at, source, ref_id, content, metadata_json" + condition + " ORDER BY occurred_at DESC LIMIT ? OFFSET ?").c_str(), values);
	return Json::object({ { "items", with_metadata(rows) }, { "total", total.at("n") }, { "limit", limit }, { "offset", offset } });
}

}
