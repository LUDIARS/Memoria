// Domain: location-and-presence
#include "place_names/recent_errors.hpp"

#include <cstddef>
#include <string>

#include <portus/util.hpp>

#include "js/text.hpp"

namespace memoria::server::place_names {

using portus::Json;

namespace {

constexpr std::size_t kMaxEntries = 20;
constexpr std::size_t kMaxLoggedUnits = 240;
constexpr std::int64_t kMsPerSecond = 1000;

}

void RecentErrors::add(std::string_view api, const Json& details) {
	Json entry = Json::object({ { "ts", portus::now_ms() / kMsPerSecond }, { "api", api } });
	for (const Json::Member& detail : details.members()) entry.set(detail.first, detail.second);
	{
		const std::lock_guard lock(mutex_);
		entries_.push_front(std::move(entry));
		if (entries_.size() > kMaxEntries) entries_.pop_back();
	}
	log_.warn("[place-resolver] " + std::string(api) + " " + js::slice_units(details.dump(), kMaxLoggedUnits));
}

Json RecentErrors::list() const {
	const std::lock_guard lock(mutex_);
	return Json::object({ { "recent_errors", Json(Json::Array(entries_.begin(), entries_.end())) } });
}

}
