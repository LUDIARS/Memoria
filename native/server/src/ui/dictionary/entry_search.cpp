// Domain: web-frontend
#include "ui/dictionary/entry_search.hpp"

#include "ui/address.hpp"

namespace memoria::server::ui::dictionary_screen {

using portus::Json;

Json find_entry(const Visit& visit, std::string_view term) {
	const Json found = visit.get(address("/api/dictionary", { { "q", term } }));		//含むもの全部が返るので、同じものを選ぶ
	for (const Json& entry : found.at("items").items()) {
		if (entry.at("term").as_string() == term) return entry;
	}
	return {};
}

}
