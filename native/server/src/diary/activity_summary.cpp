// Domain: memo-and-diary
#include "diary/activity_summary.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>
#include <vector>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"
#include "diary/stored_time.hpp"

namespace memoria::server::diary {

using portus::Json;

namespace {

constexpr std::size_t kMaxItems = 100;
constexpr std::size_t kHours = 24;

struct KindCount {
	std::string kind;
	double count = 0;
	std::array<double, kHours> hourly{};
};

//出てきた順
std::vector<KindCount> count_by_kind(const Json::Array& events) {
	std::vector<KindCount> counts;
	for (const Json& event : events) {
		const std::string& kind = event.at("kind").as_string();
		auto found = std::ranges::find(counts, kind, &KindCount::kind);
		if (found == counts.end()) found = counts.insert(found, { .kind = kind });
		found->count += 1;
		if (const std::optional<int> hour = local_hour(event.at("occurred_at").as_string())) found->hourly[static_cast<std::size_t>(*hour)] += 1;
	}
	return counts;
}

Json describe_event(const Json& event) {
	Json out = Json::object();
	for (const char* key : { "id", "kind", "occurred_at", "source", "ref_id", "content" }) out.set(key, event.at(key));
	out.set("metadata", db::parsed_or_null(event.at("metadata_json")));
	return out;
}

}

Json summarize_activity(db::Database& db, const std::string& date) {
	const Json rows = db::select_all(db, R"sql(
		SELECT id, kind, occurred_at, source, ref_id, content, metadata_json
		FROM activity_events
		WHERE date(occurred_at, 'localtime') = ?
		ORDER BY occurred_at ASC)sql", { date });
	const Json::Array& events = rows.items();

	Json kinds = Json::object();
	Json hourly = Json::object();
	for (const KindCount& kind : count_by_kind(events)) {
		kinds.set(kind.kind, kind.count);
		Json hours = Json::array();
		for (const double count : kind.hourly) hours.push_back(count);
		hourly.set(kind.kind, std::move(hours));
	}
	Json items = Json::array();
	const std::size_t shown = std::min(events.size(), kMaxItems);
	for (std::size_t back = 1; back <= shown; ++back) items.push_back(describe_event(events[events.size() - back]));
	return Json::object({
		{ "total", events.size() }, { "kinds", std::move(kinds) }, { "hourly", std::move(hourly) }, { "items", std::move(items) },
		{ "page", Json::object({ { "limit", kMaxItems }, { "offset", 0 }, { "returned", shown } }) },
	});
}

}
