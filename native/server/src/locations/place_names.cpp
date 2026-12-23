#include "locations/place_names.hpp"

#include <stdexcept>

namespace memoria::server::locations {

using portus::Json;

PlaceNames not_ported_place_names() {
	return {
		.resolve_batch = [](double, double) -> Json { throw std::logic_error("場所の名前 (B6) はまだ C++ 版に移していません"); },
		.recent_errors = [] { return Json::object({ { "recent_errors", Json::array() } }); },
	};
}

}
