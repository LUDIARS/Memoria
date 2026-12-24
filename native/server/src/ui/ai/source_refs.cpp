// Domain: web-frontend
#include "ui/ai/source_refs.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

#include "ui/parts.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;

namespace {

constexpr std::size_t kMaxShown = 8;

std::string label_of(const Json& source) {
	std::string label;
	for (const char* const key : { "repo", "kind", "ref" }) {
		const std::string& part = source.at(key).as_string();
		if (!part.empty()) label += (label.empty() ? "" : " · ") + part;
	}
	return label.empty() ? "source" : label;
}

}

Html source_badges(const Json& sources) {
	const std::size_t count = std::min(kMaxShown, sources.items().size());
	Html badges;
	for (std::size_t i = 0; i < count; ++i) badges += badge(label_of(sources.items()[i]), "plain");
	return badges.empty() ? badges : html(R"(<div class="kinds">{}</div>)", badges);
}

}
