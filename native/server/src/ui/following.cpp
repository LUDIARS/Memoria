// Domain: web-frontend
#include "ui/following.hpp"

#include <portus/json.hpp>

#include "ui/address.hpp"

namespace memoria::server::ui {

std::string running_chain(const Visit& visit, std::string_view root, std::string_view target) {
	if (target.empty()) return "";
	const portus::Json found = visit.get(address("/api/chains/running", { { "operation", std::string(root) }, { "target", std::string(target) } }));
	const std::string& chain = found.at("chain").as_string();
	return chain.empty() ? "" : chain + "/" + found.at("call").as_string();
}

Following follow(const Visit& visit, bool is_waiting, std::string_view root, std::string_view target, std::string_view seconds) {
	if (!is_waiting) return {};
	return { .seconds = std::string(seconds), .chains = running_chain(visit, root, target) };
}

}
