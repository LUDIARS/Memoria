// Domain: ai-hub
#include "ai_hub/tags.hpp"

#include <algorithm>
#include <string_view>
#include <unordered_set>
#include <utility>

#include <portus/text.hpp>

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

constexpr std::string_view kOtherCategory = "その他";
constexpr std::string_view kCategories[] = { "言語", kProjectCategory, "内容タイプ", "技術領域", kOtherCategory };

std::string trimmed_text(const Json& value) {
	return std::string(portus::ecma_trim(value.as_string()));
}

//入れた順のまま、同じものを 1 つにする
class TagSet {
public:
	void add(const Json& tag) {
		if (seen_.insert(tag_key(tag)).second) tags_.push_back(tag);
	}
	[[nodiscard]] Json take() { return std::move(tags_); }

private:
	Json tags_ = Json::array();
	std::unordered_set<std::string> seen_;
};

}

Json make_tag(std::string category, std::string value) {
	return Json::object({ { "category", std::move(category) }, { "value", std::move(value) } });
}

std::string tag_key(const Json& tag) {
	return tag.at("category").as_string() + " " + tag.at("value").as_string();
}

Json stored_tags(const Json& written) {
	Json out = Json::array();
	for (const Json& one : written.items()) {
		std::string category = trimmed_text(one.at("category"));
		std::string value = trimmed_text(one.at("value"));
		if (!category.empty() && !value.empty()) out.push_back(make_tag(std::move(category), std::move(value)));
	}
	return out;
}

Json suggested_tags(const Json& written) {
	TagSet tags;
	for (const Json& one : written.items()) {
		std::string category = trimmed_text(one.at("category"));
		std::string value = trimmed_text(one.at("value"));
		if (value.empty()) continue;
		if (std::ranges::find(kCategories, category) == std::ranges::end(kCategories)) category = kOtherCategory;
		tags.add(make_tag(std::move(category), std::move(value)));
	}
	return tags.take();
}

Json merged_tags(const Json& first, const Json& second) {
	TagSet tags;
	for (const Json* const list : { &first, &second }) {
		for (const Json& tag : list->items()) tags.add(tag);
	}
	return tags.take();
}

}
