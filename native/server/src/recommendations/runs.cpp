// Domain: daily-briefing
#include "recommendations/runs.hpp"

#include <utility>

#include "recommendations/store.hpp"

namespace memoria::server::recommendations {

Runs::Runs(db::SharedDatabase& database) : database_(database) {
	database_.with([](db::Database& db) { fail_interrupted_runs(db); });
}

bool Runs::is_running() {
	const std::lock_guard lock(mutex_);
	return in_flight_ || database_.with(has_running);
}

std::optional<std::int64_t> Runs::start(bool replace, const Begin& begin) {
	const std::lock_guard lock(mutex_);
	std::int64_t id = 0;
	const bool started = database_.with([&](db::Database& db) {
		if (replace) cancel_running(db, "superseded_by_force_run");
		else if (in_flight_ || has_running(db)) return false;
		id = insert_run(db);
		return true;
	});
	if (!started) return std::nullopt;
	abandon();
	in_flight_ = { id, begin(id) };
	if (is_stopping_) in_flight_->stop();
	return id;
}

Runs::Cancelled Runs::cancel(std::string_view reason) {
	const std::lock_guard lock(mutex_);
	const bool had_in_flight = in_flight_.has_value();
	abandon();
	return { database_.with([&](db::Database& db) { return cancel_running(db, reason); }), had_in_flight };
}

void Runs::withdraw(std::int64_t id, std::string_view reason) {
	const std::lock_guard lock(mutex_);
	if (!in_flight_ || in_flight_->id != id) return;
	abandon();
	database_.with([&](db::Database& db) { cancel_running(db, reason); });
}

bool Runs::is_current(std::int64_t id) {
	const std::lock_guard lock(mutex_);
	return in_flight_ && in_flight_->id == id;
}

void Runs::stop() {
	const std::lock_guard lock(mutex_);
	is_stopping_ = true;
	if (in_flight_) in_flight_->stop();
}

void Runs::abandon() {
	if (in_flight_) in_flight_->stop();
	in_flight_.reset();
}

void Runs::finished(std::int64_t id) {
	const std::lock_guard lock(mutex_);
	if (in_flight_ && in_flight_->id == id) in_flight_.reset();
}

void Runs::fail(std::int64_t id, std::string_view error) {
	database_.with([&](db::Database& db) { fail_run(db, id, error); });
	finished(id);
}

}
