#include "shopping/config_check.hpp"

#include <algorithm>
#include <initializer_list>
#include <set>
#include <string>
#include <utility>

#include <portus/text.hpp>

#include "input_check/checker.hpp"
#include "net/web_url.hpp"

namespace memoria::server::shopping {

using portus::Json;

namespace {

using input_check::Path;
using input_check::child;

constexpr std::size_t kMaxNameChars = 80;
constexpr const char* kIdPattern = "/^[a-zA-Z0-9_-]+$/";

class ConfigChecker {
public:
	Json config(const Json& written);
	Json take_issues() { return check_.take_issues(); }

private:
	Json name(const Json* value, const Path& path, bool is_id);
	Json url(const Json* value, const Path& path, bool is_search);
	Json source(const Json& written, const Path& path);
	Json sources(const Json* value, const Path& path);
	void unique_ids(const Json& sources);

	input_check::Checker check_;
};

Json ConfigChecker::name(const Json* value, const Path& path, bool is_id) {
	Json name = check_.text(value, path, { .min = 1, .max = kMaxNameChars });
	const std::string& text = name.as_string();
	const auto is_id_char = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; };
	if (is_id && name.is_string() && (text.empty() || !std::ranges::all_of(text, is_id_char))) {
		check_.add({ { "origin", "string" }, { "code", "invalid_format" }, { "format", "regex" }, { "pattern", kIdPattern } }, path, std::string("Invalid string: must match pattern ") + kIdPattern);
	}
	return name;
}

Json ConfigChecker::url(const Json* value, const Path& path, bool is_search) {
	if (is_search && value && value->is_null()) return {};
	if (!value || !value->is_string()) {
		if (!is_search) {
			check_.add_wrong_type("string", value, path);
			return {};
		}
		const auto wrong = [&](const char* expected) {
			return Json::array({ Json::object({ { "expected", expected }, { "code", "invalid_type" }, { "path", Json::array() },
				{ "message", std::string("Invalid input: expected ") + expected + ", received " + input_check::type_name(value) } }) });
		};
		check_.add({ { "code", "invalid_union" }, { "errors", Json::array({ wrong("string"), wrong("null") }) } }, path, "Invalid input");
		check_.mark_fatal();
		return {};
	}
	const std::string text(portus::ecma_trim(value->as_string()));
	const std::optional<net::WebUrl> parsed = check_.url(text, path);
	if (parsed && !net::is_http(*parsed)) check_.add_custom(path, "http(s) URL required");
	if (is_search && text.find("{query}") == std::string::npos) check_.add_custom(path, "{query} placeholder required");
	return text;
}

Json ConfigChecker::source(const Json& written, const Path& path) {
	if (!check_.object(&written, path)) return {};
	const int fatal_before = check_.fatal_count();
	const auto at = [&](const char* key) { return child(path, key); };
	Json out = Json::object();
	out.set("id", name(written.find("id"), at("id"), true));
	out.set("name", name(written.find("name"), at("name"), false));
	out.set("kind", check_.choice(written.find("kind"), at("kind"), { "flyer", "online", "sale" }));
	out.set("pageUrl", url(written.find("pageUrl"), at("pageUrl"), false));
	out.set("searchUrlTemplate", url(written.find("searchUrlTemplate"), at("searchUrlTemplate"), true));
	out.set("shippingMode", check_.choice(written.find("shippingMode"), at("shippingMode"), { "page", "free", "in_store", "flat" }));
	const Json* const flat = written.find("flatShippingYen");
	out.set("flatShippingYen", flat && flat->is_null() ? Json() : check_.integer(flat, at("flatShippingYen"), 0, 1'000'000));
	out.set("enabled", check_.boolean(written.find("enabled"), at("enabled")));
	if (check_.fatal_count() == fatal_before && out.at("shippingMode").as_string() == "flat" && out.at("flatShippingYen").is_null()) {
		check_.add_custom(at("flatShippingYen"), "flat shipping amount required");
	}
	return out;
}

Json ConfigChecker::sources(const Json* value, const Path& path) {
	if (!check_.array(value, path)) return {};
	Json out = Json::array();
	for (std::size_t i = 0; i < value->items().size(); ++i) out.push_back(source(value->items()[i], child(path, i)));
	if (value->items().size() > kMaxSources) check_.add_size("array", true, kMaxSources, path, "have <=" + std::to_string(kMaxSources) + " items");
	return out;
}

void ConfigChecker::unique_ids(const Json& sources) {
	std::set<std::string> ids;
	for (std::size_t i = 0; i < sources.items().size(); ++i) {
		if (!ids.insert(sources.items()[i].at("id").as_string()).second) check_.add_custom({ "sources", i, "id" }, "duplicate source id");
	}
}

Json ConfigChecker::config(const Json& written) {
	if (!check_.object(&written, {})) return {};
	Json out = Json::object();
	const Json* const version = written.find("defaultsVersion");
	out.set("defaultsVersion", version ? check_.integer(version, { "defaultsVersion" }, 0, kDefaultsVersion) : Json(0));
	out.set("enabled", check_.boolean(written.find("enabled"), { "enabled" }));
	out.set("refreshHour", check_.integer(written.find("refreshHour"), { "refreshHour" }, 0, 23));
	out.set("maxItemsPerSource", check_.integer(written.find("maxItemsPerSource"), { "maxItemsPerSource" }, 1, 20));
	out.set("sources", sources(written.find("sources"), { "sources" }));
	if (check_.fatal_count() == 0) unique_ids(out.at("sources"));
	return out;
}

}

CheckedConfig check_config(const Json& written) {
	ConfigChecker checker;
	Json config = checker.config(written);
	return { std::move(config), checker.take_issues() };
}

}
