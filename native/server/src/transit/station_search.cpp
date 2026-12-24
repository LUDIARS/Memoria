// Domain: transit-rides
#include "transit/station_search.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <tuple>
#include <vector>

#include <portus/text.hpp>

#include "transit/earth.hpp"

namespace memoria::server::transit {

using portus::Json;

namespace {

constexpr double kMaxCandidates = 50;

struct Candidate {
	std::int64_t match_rank = 0;		//0 は名前の始まりが合ったもの
	std::string name;
	std::optional<std::string> prefecture;
	std::vector<std::string> lines;
	geo::Point at;
	bool is_terminal = false;
	std::optional<double> distance_m;
};

//同じ駅は路線ごとに行があるので、駅と都道府県でまとめる
std::vector<Candidate> matching_stations(db::Database& db, const std::string& name) {
	std::vector<Candidate> found;
	const std::string prefix = name + "%";
	db.prepare(R"sql(
		SELECT name, line, prefecture, lat, lon, is_terminal,
		       CASE WHEN name LIKE ? THEN 0 ELSE 1 END AS match_rank
		FROM stations
		WHERE name LIKE ? OR name LIKE ?
		ORDER BY match_rank ASC, name ASC, prefecture ASC
		LIMIT 300)sql")
		.bind_all(prefix, prefix, "%" + prefix).for_each([&](const auto& row) {
			std::string station = row.column_text(0);
			std::string line = row.column_text(1);
			std::optional<std::string> prefecture = row.template column_optional<std::string>(2);
			const bool is_terminal = row.column_int64(5) != 0;
			const auto same = std::ranges::find_if(found, [&](const Candidate& other) { return other.name == station && other.prefecture == prefecture; });
			if (same == found.end()) {
				found.push_back({ row.column_int64(6), std::move(station), std::move(prefecture), { std::move(line) }, { row.column_double(3), row.column_double(4) }, is_terminal, {} });
				return;
			}
			if (std::ranges::find(same->lines, line) == same->lines.end()) same->lines.push_back(std::move(line));
			same->is_terminal = same->is_terminal || is_terminal;
		});
	return found;
}

Json to_json(const Candidate& station) {
	Json lines = Json::array();
	for (const std::string& line : station.lines) lines.push_back(line);
	Json out = Json::object({
		{ "name", station.name }, { "prefecture", station.prefecture ? Json(*station.prefecture) : Json() }, { "lines", std::move(lines) },
		{ "lat", station.at.latitude }, { "lon", station.at.longitude }, { "is_terminal", station.is_terminal },
	});
	if (station.distance_m) out.set("distance_m", *station.distance_m);
	return out;
}

}

Json find_stations(db::Database& db, const StationQuery& query) {
	const std::string name(portus::ecma_trim(query.name));
	if (name.empty()) return Json::array();
	std::vector<Candidate> stations = matching_stations(db, name);
	if (query.origin) {
		for (Candidate& station : stations) station.distance_m = distance_m(station.at, *query.origin);
	}
	const auto order = [](const Candidate& station) { return std::tuple(station.match_rank, !station.is_terminal, station.distance_m.value_or(0), std::string_view(station.name)); };
	std::ranges::stable_sort(stations, {}, order);
	const auto count = static_cast<std::size_t>(std::clamp(query.limit, 1.0, kMaxCandidates));
	if (stations.size() > count) stations.resize(count);
	Json out = Json::array();
	for (const Candidate& station : stations) out.push_back(to_json(station));
	return out;
}

std::optional<geo::Point> latest_position(db::Database& db) {
	return db.prepare("SELECT lat, lon FROM gps_locations ORDER BY recorded_at DESC LIMIT 1")
		.first([](const auto& row) { return geo::Point{ row.column_double(0), row.column_double(1) }; });
}

}
