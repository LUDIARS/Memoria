// Domain: persistence
#include "db/day_window.hpp"

#include <portus/json.hpp>

#include "js/coerce.hpp"

namespace memoria::server::db {

std::string days_ago(double days) {
	return "-" + js::to_string(portus::Json(days)) + " days";
}

}
