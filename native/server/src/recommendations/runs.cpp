#include "recommendations/runs.hpp"

#include <utility>

#include "recommendations/store.hpp"

namespace memoria::server::recommendations {

Runs::Runs(db::SharedDatabase& database, Launch launch) : database_(database), launch_(std::move(launch)) {}

bool Runs::is_running() {
	const std::lock_guard lock(mutex_);
	return in_flight_ || database_.with(has_running);
}

std::optional<std::int64_t> Runs::start(bool replace) {
	std::int64_t id = 0;
	{
		const std::lock_guard lock(mutex_);
		const bool started = database_.with([&](db::Database& db) {
			if (replace) cancel_running(db, "superseded_by_force_run");
			else if (in_flight_ || has_running(db)) return false;
			id = insert_run(db);
			return true;
		});
		if (!started) return std::nullopt;
		in_flight_ = id;
	}
	launch_(*this, id);
	return id;
}

Runs::Cancelled Runs::cancel(std::string_view reason) {
	const std::lock_guard lock(mutex_);
	const bool had_in_flight = in_flight_.has_value();
	in_flight_.reset();
	return { database_.with([&](db::Database& db) { return cancel_running(db, reason); }), had_in_flight };
}

void Runs::finished(std::int64_t id) {
	const std::lock_guard lock(mutex_);
	if (in_flight_ == id) in_flight_.reset();
}

void Runs::fail(std::int64_t id, std::string_view error) {
	database_.with([&](db::Database& db) { fail_run(db, id, error); });
	finished(id);
}

void not_ported_launch(Runs& runs, std::int64_t id) {
	runs.fail(id, "おすすめ (C3) はまだ C++ 版に移していません");
}

}
