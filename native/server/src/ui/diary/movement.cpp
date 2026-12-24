// Domain: web-frontend
#include "ui/diary/movement.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "geo/distance.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

//続く 2 点の速さが、この間なら歩き
constexpr double kMinWalkKmh = 1;
constexpr double kMaxWalkKmh = 5;
//1 日に歩いた距離の上限。超えた分は、GPS の揺れや見誤りとみて乗り物に数える
constexpr double kMaxWalkM = 20'000;
constexpr double kKmhPerMeterPerSecond = 3.6;
constexpr double kMsPerSecond = 1000;
constexpr double kSecondsPerMinute = 60;

std::optional<std::int64_t> time_of(const Json& point) {
	const std::string& text = point.at("recorded_at").as_string();
	return text.contains('T') ? js::parse_date(text) : js::parse_utc(text);
}

geo::Point place_of(const Json& point) {
	return { .latitude = point.at("lat").as_number(), .longitude = point.at("lon").as_number() };
}

}

Movement movement_of(const Json& points) {
	double walked_m = 0;
	double walking = 0;		//秒
	double riding = 0;
	double still = 0;
	const auto& all = points.items();
	for (std::size_t at = 1; at < all.size(); ++at) {
		const std::optional<std::int64_t> from = time_of(all[at - 1]);
		const std::optional<std::int64_t> to = time_of(all[at]);
		if (!from || !to || *to <= *from) continue;
		const double seconds = static_cast<double>(*to - *from) / kMsPerSecond;
		const double meters = geo::meters_between(place_of(all[at - 1]), place_of(all[at]));
		const double speed = meters / seconds * kKmhPerMeterPerSecond;
		if (speed < kMinWalkKmh) {
			still += seconds;
		} else if (speed > kMaxWalkKmh) {
			riding += seconds;
		} else {
			const double counted = std::clamp(kMaxWalkM - walked_m, 0.0, meters);
			const double counted_seconds = seconds * counted / meters;		//速さが下限より上なので、meters は 0 にならない
			walked_m += counted;
			walking += counted_seconds;
			riding += seconds - counted_seconds;
		}
	}
	return { .walking_minutes = walking / kSecondsPerMinute, .riding_minutes = riding / kSecondsPerMinute, .still_minutes = still / kSecondsPerMinute };
}

}
