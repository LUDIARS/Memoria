// Domain: tabula-integration
#include "tabula/article_document.hpp"

#include <algorithm>
#include <cstddef>

#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::tabula {

using portus::Json;

Document article_document(const Json& article) {
	//Tabula が受け取る長さと数
	constexpr std::size_t kMaxTitleUnits = 200;
	constexpr std::size_t kMaxTagUnits = 64;
	constexpr std::size_t kMaxTags = 32;
	Document document;
	const std::string& title = article.at("title").as_string();
	document.title = js::slice_units(title.empty() ? "AI 記事" : title, kMaxTitleUnits);
	document.tags.push_back("ai-article");
	for (const Json& tag : article.at("tags").items()) {
		const Json name = js::slice_units(tag.at("category").as_string() + ":" + tag.at("value").as_string(), kMaxTagUnits);
		const auto& names = document.tags.items();
		if (names.size() < kMaxTags && std::ranges::find(names, name) == names.end()) document.tags.push_back(name);
	}
	document.source_kind = "ai_article";
	document.source_ref = js::to_string(article.at("id"));
	document.elements.push_back(Json::object({ { "block_type", "text" }, { "text", article.at("body_md") } }));
	return document;
}

}
