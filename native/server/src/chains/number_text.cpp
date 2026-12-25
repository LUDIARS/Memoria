// Domain: service-runtime
#include "chains/number_text.hpp"

#include <algorithm>

#include "js/coerce.hpp"

namespace memoria::server::chains {

using portus::Json;

Json numbers_as_text(const Json& value, std::initializer_list<std::string_view> keys) {
	if (value.is_array()) {
		Json out = Json::array();
		for (const Json& item : value.items()) out.push_back(numbers_as_text(item, keys));
		return out;
	}
	if (!value.is_object()) return value;
	Json out = Json::object({});
	for (const auto& [key, item] : value.members()) {
		const bool is_named = item.is_number() && std::ranges::find(keys, std::string_view(key)) != keys.end();
		out.set(key, is_named ? Json(js::to_string(item)) : numbers_as_text(item, keys));
	}
	return out;
}

}
