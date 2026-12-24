// Domain: clever-search
#include "clever_search/query.hpp"

#include <portus/util.hpp>

#include "js/lower_case.hpp"
#include "js/nfkc.hpp"
#include "js/utf8.hpp"

namespace memoria::server::clever_search {

std::string normalize_query(std::string_view text) {
	return js::to_lower_case(js::collapse_whitespace(js::nfkc(text)));
}

std::vector<std::string> terms_of(std::string_view normalized_query) {
	std::vector<std::string> terms = portus::split(normalized_query, ' ');
	std::erase(terms, "");
	return terms;
}

}
