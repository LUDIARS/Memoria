// Domain: location-and-presence
#include "locations/compress.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace memoria::server::locations {

using portus::Json;

namespace {

struct Row {
	std::int64_t id = 0;
	std::string recorded_at;
	geo::Point at;
	std::int64_t samples = 1;		//この行が代表する、届いた点の数
	std::string samples_first_at;
};

struct Counts {
	std::size_t before = 0;
	std::size_t deleted = 0;
	std::size_t segments = 0;
};

std::vector<std::optional<std::string>> known_devices(db::Database& db) {
	std::vector<std::optional<std::string>> out;
	db.prepare("SELECT DISTINCT device_id FROM gps_locations WHERE user_id = 'me'").for_each([&](const auto& row) {
		out.push_back(row.column_is_null(0) ? std::nullopt : std::optional(row.column_text(0)));
	});
	return out;
}

std::vector<Row> read_track(db::Database& db, const std::optional<std::string>& device_id) {
	std::vector<Row> out;
	db.prepare(R"sql(
		SELECT id, recorded_at, lat, lon, samples_count, samples_first_at
		FROM gps_locations
		WHERE user_id = 'me' AND IFNULL(device_id, '') = IFNULL(?, '')
		ORDER BY recorded_at ASC)sql")
		.bind_all(device_id).for_each([&](const auto& row) {
			const std::int64_t samples = row.column_int64(4);
			out.push_back({ row.column_int64(0), row.column_text(1), { row.column_double(2), row.column_double(3) }, samples == 0 ? 1 : samples, row.column_is_null(5) ? "" : row.column_text(5) });
		});
	return out;
}

//first から始まる、止まっている間の終わり (その次の番号)。始めの点と直前の点の両方から近い間だけ続く
std::size_t end_of_stay(const std::vector<Row>& track, std::size_t first, double threshold_m) {
	std::size_t next = first + 1;
	while (next < track.size() && geo::meters_between(track[first].at, track[next].at) < threshold_m
		&& geo::meters_between(track[next - 1].at, track[next].at) < threshold_m) ++next;
	return next;
}

Counts compress_track(db::Database& db, const std::vector<Row>& track, double threshold_m) {
	Counts counts{ .before = track.size() };
	lapilli::sqlite::Transaction tx(db);
	auto remove = db.prepare("DELETE FROM gps_locations WHERE id = ?");
	auto keep = db.prepare("UPDATE gps_locations SET samples_count = ?, samples_first_at = ? WHERE id = ?");
	for (std::size_t first = 0; first < track.size();) {
		const std::size_t end = end_of_stay(track, first, threshold_m);
		++counts.segments;
		if (end - first > 2) {
			const std::size_t last = end - 1;
			std::int64_t samples = 0;
			for (std::size_t i = first + 1; i <= last; ++i) samples += track[i].samples;
			for (std::size_t i = first + 1; i < last; ++i) remove.bind_all(track[i].id).run();
			const Row& second = track[first + 1];
			keep.bind_all(samples, second.samples_first_at.empty() ? second.recorded_at : second.samples_first_at, track[last].id).run();
			counts.deleted += last - first - 1;
		}
		first = end;
	}
	tx.commit();
	return counts;
}

}

Json compress_history(db::Database& db, const std::optional<std::string>& device_id, double threshold_m) {
	constexpr std::size_t kMinTrack = 3;	//2 行以下は、もう縮まない
	const std::vector<std::optional<std::string>> devices = device_id ? std::vector{ device_id } : known_devices(db);
	Json described = Json::array();
	Counts total;
	for (const std::optional<std::string>& device : devices) {
		const std::vector<Row> track = read_track(db, device);
		const bool is_short = track.size() < kMinTrack;
		const Counts counts = is_short ? Counts{ track.size(), 0, track.empty() ? 0u : 1u } : compress_track(db, track, threshold_m);
		described.push_back(Json::object({
			{ "device_id", device ? Json(*device) : Json() }, { "before", counts.before }, { "after", counts.before - counts.deleted },
			{ "deleted", counts.deleted }, { "segments", counts.segments },
		}));
		total.before += counts.before;
		total.deleted += counts.deleted;
		if (!is_short) total.segments += counts.segments;	//短い端末の分は合計に入れない (Node 版と同じ)
	}
	return Json::object({
		{ "devices", std::move(described) }, { "total_deleted", total.deleted }, { "total_segments", total.segments }, { "total_kept", total.before - total.deleted },
	});
}

}
