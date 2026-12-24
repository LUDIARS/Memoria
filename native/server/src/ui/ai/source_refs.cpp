#include "ui/ai/source_refs.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

#include "ui/parts.hpp"

namespace memoria::server::ui::ai_screen {

using portus::Json;

namespace {

constexpr std::size_t kMaxShown = 8;

Json parsed_list(const std::string& text) {
	if (text.empty()) return Json::array();
	try {
		return Json::parse(text);
	} catch (const portus::JsonError&) {
		return Json::array();		//壊れた列は、印を出さないだけにする
	}
}

std::string label_of(const Json& source) {
	std::string label;
	for (const char* const key : { "repo", "kind", "ref" }) {
		const std::string& part = source.at(key).as_string();
		if (!part.empty()) label += (label.empty() ? "" : " · ") + part;
	}
	return label.empty() ? "source" : label;
}

}

Html source_badges(const Json& source_refs) {
	const Json sources = parsed_list(source_refs.as_string());
	const std::size_t count = std::min(kMaxShown, sources.items().size());
	Html badges;
	for (std::size_t i = 0; i < count; ++i) badges += badge(label_of(sources.items()[i]), "plain");
	return badges.empty() ? badges : html(R"(<div class="kinds">{}</div>)", badges);
}

}
