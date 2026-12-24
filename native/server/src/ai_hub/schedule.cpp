// Domain: ai-hub
#include "ai_hub/schedule.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/local_time.hpp"

namespace memoria::server::ai_hub {

namespace {

struct Clock {
	int hour = 6;
	int minute = 0;
};

//"6:00" か "06:00"。違う形なら 6 時
Clock read_clock(const std::string& written) {
	const std::string_view text = portus::ecma_trim(written);
	const std::size_t colon = text.find(':');
	const auto digit = [&](std::size_t at) { return text[at] >= '0' && text[at] <= '9' ? text[at] - '0' : -1; };
	if ((colon != 1 && colon != 2) || text.size() != colon + 3) return {};
	for (std::size_t at = 0; at < text.size(); ++at) {
		if (at != colon && digit(at) < 0) return {};
	}
	const int hour = colon == 1 ? digit(0) : digit(0) * 10 + digit(1);
	return { std::min(23, hour), std::min(59, digit(colon + 1) * 10 + digit(colon + 2)) };
}

std::string key_of(std::string_view name, const char* item) {
	return std::string(name) + "." + item;
}

}

bool is_due(const settings::Values& settings, std::string_view name, std::int64_t now_ms) {
	if (settings.find(key_of(name, "enabled")).value_or("1") != "1") return false;
	const Clock clock = read_clock(settings.text(key_of(name, "time")));
	const js::LocalTime now = js::local_time(now_ms);
	return now.hour == clock.hour && now.minute == clock.minute && settings.find(key_of(name, "last_date")) != js::local_date(now_ms);
}

Schedule::Schedule(ScheduleDeps deps)
	: deps_(std::move(deps)),
	  digest_("ai-hub digest", [this] {
		  if (const std::int64_t now = portus::now_ms(); claim("ai_digest", now)) deps_.make_digest(js::local_date_shifted(now, -1));
	  }, deps_.log),
	  advice_("ai-hub advice", [this] {
		  if (const std::int64_t now = portus::now_ms(); claim("ai_advice", now)) deps_.make_advice(js::local_date(now));
	  }, deps_.log) {}

void Schedule::start() {
	constexpr runtime::PeriodicTask::Schedule kEveryMinute{ .first_delay = std::chrono::minutes(1), .interval = std::chrono::minutes(1) };
	digest_.schedule(kEveryMinute);
	advice_.schedule(kEveryMinute);
}

void Schedule::stop() {
	digest_.stop();
	advice_.stop();
}

bool Schedule::claim(std::string_view name, std::int64_t now_ms) {
	return deps_.database.with([&](db::Database& db) {
		if (!is_due(settings::load(db), name, now_ms)) return false;
		settings::save(db, { { key_of(name, "last_date"), js::local_date(now_ms) } });
		return true;
	});
}

}
