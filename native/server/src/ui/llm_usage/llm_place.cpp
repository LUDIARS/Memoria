// Domain: web-frontend
#include "ui/llm_usage/llm_place.hpp"

#include <utility>

#include "ui/address.hpp"

namespace memoria::server::ui::llm_screen {

LlmPlace LlmPlace::read(const Visit& visit) {
	return { .from = visit.query("from"), .to = visit.query("to"), .span = visit.query("span"), .start = visit.query("start") };
}

std::string LlmPlace::address(const std::string& path) const {
	return ui::address(path, { { "from", from }, { "to", to }, { "span", span }, { "start", start } });
}

LlmPlace LlmPlace::with_start(std::string value) const {
	LlmPlace moved = *this;
	moved.start = std::move(value);
	return moved;
}

}
