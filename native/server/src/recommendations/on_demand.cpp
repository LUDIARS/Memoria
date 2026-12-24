// Domain: daily-briefing
#include "recommendations/on_demand.hpp"

#include <chrono>
#include <optional>
#include <stdexcept>
#include <string>

#include "db/parsed_column.hpp"
#include "recommendations/store.hpp"
#include "runtime/wait.hpp"

namespace memoria::server::recommendations {

using portus::Json;

Json make_now(Runs& runs, db::SharedDatabase& database, const runtime::StopFlag& stop) {
	constexpr std::chrono::milliseconds kCheckEvery{ 200 };
	const std::optional<std::int64_t> id = runs.start(true);
	if (!id) throw std::runtime_error("could not start a recommendation run");
	for (;;) {
		const Json run = database.with([&](db::Database& db) { return find_run(db, static_cast<double>(*id)); });
		const std::string& status = run.at("status").as_string();
		if (status == "done") {
			Json items = db::parsed_or_null(run.at("results_json"));
			return items.is_array() ? items : Json::array();
		}
		if (status != "running") {
			const std::string& reason = run.at("error").as_string();
			throw std::runtime_error(reason.empty() ? "the recommendation run was " + status : reason);
		}
		runtime::wait_for(kCheckEvery, stop);
	}
}

}
