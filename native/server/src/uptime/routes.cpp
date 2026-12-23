#include "uptime/routes.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include <memoria/shared/file_text.hpp>

#include "db/json_row.hpp"
#include "db/parsed_column.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"

namespace memoria::server::uptime {

using portus::Json;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr double kDefaultLimit = 200;
constexpr int kDowntimeThresholdMs = 5 * 60'000;	//これより長く途切れたら、再起動ではなく停止とみなす
constexpr std::size_t kMaxHeartbeatBytes = 64 * 1024;

Json with_details(const Json& rows) {
	Json out = Json::array();
	for (const Json& row : rows.items()) {
		Json item = row;
		item.set("details", db::parsed_or_null(row.at("details_json")));
		out.push_back(std::move(item));
	}
	return out;
}

Json recent(db::Database& db, double limit) {
	return with_details(db::select_all(db, "SELECT * FROM server_events ORDER BY id DESC LIMIT ?", { limit }));
}

//その日 (この PC の時間帯) に始まったか、終わったもの
Json on_day(db::Database& db, const std::string& date) {
	return with_details(db::select_all(db, R"sql(
		SELECT * FROM server_events
		WHERE date(occurred_at, 'localtime') = ?
		   OR date(COALESCE(ended_at, occurred_at), 'localtime') = ?
		ORDER BY occurred_at ASC)sql", { date, date }));
}

Json read_heartbeat(const std::filesystem::path& file) {
	const std::optional<std::string> text = shared::read_file(file, kMaxHeartbeatBytes);
	return text ? db::parsed_or_null(Json(*text)) : Json();
}

}

http::Routes routes(db::SharedDatabase& database, const std::filesystem::path& data_dir) {
	return {
		RouteDef("GET", "/api/worklog/server-events", [&database](RequestContext& ctx) {
			const std::optional<std::string> date = http::date_query(ctx, "date");
			if (!date) return http::error_reply("invalid date", 400);
			return http::json_reply(Json::object({ { "date", *date }, { "items", database.with([&](db::Database& db) { return on_day(db, *date); }) } }));
		}),
		RouteDef("GET", "/api/events", [&database](RequestContext& ctx) {
			const double limit = http::number_query_or(ctx, "limit", kDefaultLimit);
			return http::json_reply(Json::object({ { "items", database.with([&](db::Database& db) { return recent(db, limit); }) } }));
		}),
		RouteDef("GET", "/api/uptime", [file = data_dir / "heartbeat.json"](RequestContext&) {
			return http::json_reply(Json::object({ { "heartbeat", read_heartbeat(file) }, { "downtime_threshold_ms", kDowntimeThresholdMs } }));
		}),
	};
}

}
