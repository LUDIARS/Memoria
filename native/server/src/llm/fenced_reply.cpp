// Domain: ai-hub
#include "llm/fenced_reply.hpp"

#include <portus/text.hpp>
#include <portus/util.hpp>

namespace memoria::server::llm {

using portus::Json;

std::string_view inside_fence(std::string_view reply) {
	constexpr std::string_view kFence = "```";
	constexpr std::string_view kLanguage = "json";
	const std::size_t open = reply.find(kFence);
	if (open == std::string_view::npos) return portus::ecma_trim(reply);
	std::string_view inside = reply.substr(open + kFence.size());
	const std::size_t close = inside.find(kFence);
	if (close == std::string_view::npos) return portus::ecma_trim(reply);
	inside = inside.substr(0, close);
	if (portus::to_lower(inside.substr(0, kLanguage.size())) == kLanguage) inside.remove_prefix(kLanguage.size());
	return portus::ecma_trim(inside);
}

Json array_in_reply(std::string_view reply) {
	const std::string_view text = inside_fence(reply);
	const std::size_t first = text.find('[');
	const std::size_t last = text.rfind(']');
	if (first == std::string_view::npos || last == std::string_view::npos || last <= first) return Json::array();
	try {
		return Json::parse(text.substr(first, last - first + 1));
	} catch (const portus::JsonError&) {
		return Json::array();
	}
}

}
