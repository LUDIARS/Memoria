// Domain: shopping-search
#include "shopping/config_check.hpp"

#include <set>
#include <string>
#include <utility>

#include "input_check/checker.hpp"

namespace memoria::server::shopping {

using portus::Json;
using input_check::Checker;
using input_check::child;
using input_check::Path;

namespace {

constexpr std::size_t kMaxNameChars = 80;

Json search_url(Checker& checker, const Json* value, const Path& path) {
	if (checker.is_neither_string_nor_null(value, path) || value->is_null()) return {};
	Json text = checker.web_url(value, path);
	if (text.as_string().find("{query}") == std::string::npos) checker.add_custom(path, "{query} placeholder required");
	return text;
}

Json check_source(Checker& checker, const Json& written, const Path& path) {
	if (!written.is_object()) {
		checker.add_wrong_type("object", &written, path);
		return {};
	}
	const int fatal_before = checker.fatal_count();
	const auto at = [&](const char* key) { return child(path, key); };
	Json out = Json::object();
	out.set("id", checker.name(written.find("id"), at("id"), kMaxNameChars, true));
	out.set("name", checker.name(written.find("name"), at("name"), kMaxNameChars, false));
	out.set("kind", checker.choice(written.find("kind"), at("kind"), { "flyer", "online", "sale" }));
	out.set("pageUrl", checker.web_url(written.find("pageUrl"), at("pageUrl")));
	out.set("searchUrlTemplate", search_url(checker, written.find("searchUrlTemplate"), at("searchUrlTemplate")));
	out.set("shippingMode", checker.choice(written.find("shippingMode"), at("shippingMode"), { "page", "free", "in_store", "flat" }));
	const Json* const flat = written.find("flatShippingYen");
	out.set("flatShippingYen", flat && flat->is_null() ? Json() : checker.integer(flat, at("flatShippingYen"), 0, 1'000'000));
	out.set("enabled", checker.boolean(written.find("enabled"), at("enabled")));
	if (checker.fatal_count() == fatal_before && out.at("shippingMode").as_string() == "flat" && out.at("flatShippingYen").is_null()) {
		checker.add_custom(at("flatShippingYen"), "flat shipping amount required");
	}
	return out;
}

Json check_sources(Checker& checker, const Json* value, const Path& path) {
	if (!value || !value->is_array()) {
		checker.add_wrong_type("array", value, path);
		return {};
	}
	Json out = Json::array();
	for (std::size_t i = 0; i < value->items().size(); ++i) out.push_back(check_source(checker, value->items()[i], child(path, i)));
	if (value->items().size() > kMaxSources) checker.add_too_big("array", kMaxSources, "items", path);
	return out;
}

void check_unique_ids(Checker& checker, const Json& sources) {
	std::set<std::string> ids;
	for (std::size_t i = 0; i < sources.items().size(); ++i) {
		if (!ids.insert(sources.items()[i].at("id").as_string()).second) checker.add_custom({ "sources", i, "id" }, "duplicate source id");
	}
}

Json check(Checker& checker, const Json& written) {
	if (!written.is_object()) {
		checker.add_wrong_type("object", &written, {});
		return {};
	}
	Json out = Json::object();
	const Json* const version = written.find("defaultsVersion");
	out.set("defaultsVersion", version ? checker.integer(version, { "defaultsVersion" }, 0, kDefaultsVersion) : Json(0));
	out.set("enabled", checker.boolean(written.find("enabled"), { "enabled" }));
	out.set("refreshHour", checker.integer(written.find("refreshHour"), { "refreshHour" }, 0, 23));
	out.set("maxItemsPerSource", checker.integer(written.find("maxItemsPerSource"), { "maxItemsPerSource" }, 1, 20));
	out.set("sources", check_sources(checker, written.find("sources"), { "sources" }));
	if (checker.fatal_count() == 0) check_unique_ids(checker, out.at("sources"));
	return out;
}

}

CheckedConfig check_config(const Json& written) {
	Checker checker;
	Json config = check(checker, written);
	return { std::move(config), checker.take_issues() };
}

}
