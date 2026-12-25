// Domain: ai-hub
#include "ai_hub/schedule.hpp"

#include <algorithm>
#include <chrono>
#include <exception>
#include <utility>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "js/local_time.hpp"

namespace memoria::server::ai_hub {

namespace {

constexpr int kAttempts = 3;
constexpr std::int64_t kRetryMs = 10 * 60 * 1000;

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

void DailyMaking::run_at(std::int64_t now_ms) {
	if (claim(now_ms)) attempt_ = Attempt{ .started_ms = now_ms, .next_ms = now_ms, .left = kAttempts };
	if (!attempt_ || now_ms < attempt_->next_ms) return;
	try {
		make_(attempt_->started_ms);
		attempt_.reset();
	} catch (const std::exception&) {
		if (--attempt_->left == 0) attempt_.reset();
		else attempt_->next_ms = now_ms + kRetryMs;
		throw;
	}
}

bool DailyMaking::claim(std::int64_t now_ms) {
	return database_.with([&](db::Database& db) {
		if (!is_due(settings::load(db), name_, now_ms)) return false;
		settings::save(db, { { key_of(name_, "last_date"), js::local_date(now_ms) } });
		return true;
	});
}

Schedule::Schedule(ScheduleDeps deps)
	: digest_making_(deps.database, "ai_digest", [make = std::move(deps.make_digest)](std::int64_t started_ms) { make(js::local_date_shifted(started_ms, -1)); }),
	  advice_making_(deps.database, "ai_advice", [make = std::move(deps.make_advice)](std::int64_t started_ms) { make(js::local_date(started_ms)); }),
	  digest_("ai-hub digest", [this] { digest_making_.run_at(portus::now_ms()); }, deps.log),
	  advice_("ai-hub advice", [this] { advice_making_.run_at(portus::now_ms()); }, deps.log) {}

void Schedule::start() {
	constexpr runtime::PeriodicTask::Schedule kEveryMinute{ .first_delay = std::chrono::minutes(1), .interval = std::chrono::minutes(1) };
	digest_.schedule(kEveryMinute);
	advice_.schedule(kEveryMinute);
}

void Schedule::stop() {
	digest_.stop();
	advice_.stop();
}

}
