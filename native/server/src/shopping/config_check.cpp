#include "shopping/config_check.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "net/web_url.hpp"

namespace memoria::server::shopping {

using portus::Json;

namespace {

using Path = std::vector<Json>;

constexpr double kMaxSafeInteger = 9007199254740991.0;
constexpr std::size_t kMaxNameChars = 80;
constexpr const char* kIdPattern = "/^[a-zA-Z0-9_-]+$/";

const char* type_name(const Json* value) {
	if (!value) return "undefined";
	if (value->is_null()) return "null";
	if (value->is_bool()) return "boolean";
	if (value->is_number()) return "number";
	if (value->is_string()) return "string";
	return value->is_array() ? "array" : "object";
}

std::size_t character_count(std::string_view utf8) {
	return static_cast<std::size_t>(std::ranges::count_if(utf8, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

Path child(Path path, Json key) {
	path.push_back(std::move(key));
	return path;
}

class Checker {
public:
	Json config(const Json& written);
	Json take_issues() { return std::move(issues_); }

private:
	void add(Json::Object issue, const Path& path, std::string message) {
		issue.emplace_back("path", Json(Json::Array(path)));
		issue.emplace_back("message", std::move(message));
		issues_.push_back(Json::from_members(std::move(issue)));
	}
	//種類が違うと、その値を使うほかの決まりは確かめない
	void add_wrong_type(const char* expected, const Json* value, const Path& path) {
		add({ { "expected", expected }, { "code", "invalid_type" } }, path, std::string("Invalid input: expected ") + expected + ", received " + type_name(value));
		++fatal_count_;
	}
	void add_size(const char* origin, bool is_too_big, double limit, const Path& path, const std::string& expected) {
		add({ { "origin", origin }, { "code", is_too_big ? "too_big" : "too_small" }, { is_too_big ? "maximum" : "minimum", limit }, { "inclusive", true } }, path,
			std::string(is_too_big ? "Too big" : "Too small") + ": expected " + origin + " to " + expected);
	}
	void add_custom(const Path& path, const char* message) {
		add({ { "code", "custom" } }, path, message);
	}

	Json boolean(const Json* value, const Path& path);
	Json integer(const Json* value, const Path& path, double min, double max);
	Json name(const Json* value, const Path& path, bool is_id);
	Json choice(const Json* value, const Path& path, std::initializer_list<const char*> options);
	Json url(const Json* value, const Path& path, bool is_search);
	Json source(const Json& written, const Path& path);
	Json sources(const Json* value, const Path& path);
	void unique_ids(const Json& sources);

	Json issues_ = Json::array();
	int fatal_count_ = 0;
};

Json Checker::boolean(const Json* value, const Path& path) {
	if (value && value->is_bool()) return *value;
	add_wrong_type("boolean", value, path);
	return {};
}

Json Checker::integer(const Json* value, const Path& path, double min, double max) {
	if (!value || !value->is_number()) {
		add_wrong_type("number", value, path);
		return {};
	}
	const double number = value->as_number();
	if (std::trunc(number) != number) {
		add({ { "expected", "int" }, { "format", "safeint" }, { "code", "invalid_type" } }, path, "Invalid input: expected int, received number");
		++fatal_count_;
		return {};
	}
	if (std::fabs(number) > kMaxSafeInteger) {
		const bool is_too_big = number > 0;
		const double limit = is_too_big ? kMaxSafeInteger : -kMaxSafeInteger;
		add({ { "code", is_too_big ? "too_big" : "too_small" }, { is_too_big ? "maximum" : "minimum", limit }, { "note", "Integers must be within the safe integer range." },
			{ "origin", "int" }, { "inclusive", true } }, path,
			std::string(is_too_big ? "Too big: expected int to be <=" : "Too small: expected int to be >=") + Json(limit).dump());
	}
	if (number < min) add_size("number", false, min, path, "be >=" + Json(min).dump());
	if (number > max) add_size("number", true, max, path, "be <=" + Json(max).dump());
	return *value;
}

Json Checker::name(const Json* value, const Path& path, bool is_id) {
	if (!value || !value->is_string()) {
		add_wrong_type("string", value, path);
		return {};
	}
	const std::string text(portus::ecma_trim(value->as_string()));
	if (text.empty()) add_size("string", false, 1, path, "have >=1 characters");
	if (character_count(text) > kMaxNameChars) add_size("string", true, kMaxNameChars, path, "have <=" + std::to_string(kMaxNameChars) + " characters");
	const auto is_id_char = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; };
	if (is_id && (text.empty() || !std::ranges::all_of(text, is_id_char))) {
		add({ { "origin", "string" }, { "code", "invalid_format" }, { "format", "regex" }, { "pattern", kIdPattern } }, path, std::string("Invalid string: must match pattern ") + kIdPattern);
	}
	return text;
}

Json Checker::choice(const Json* value, const Path& path, std::initializer_list<const char*> options) {
	if (value && value->is_string() && std::ranges::any_of(options, [&](const char* option) { return value->as_string() == option; })) return *value;
	Json values = Json::array();
	std::string shown;
	for (const char* option : options) {
		values.push_back(option);
		shown += (shown.empty() ? "\"" : "|\"") + std::string(option) + "\"";
	}
	add({ { "code", "invalid_value" }, { "values", std::move(values) } }, path, "Invalid option: expected one of " + shown);
	++fatal_count_;
	return {};
}

Json Checker::url(const Json* value, const Path& path, bool is_search) {
	if (is_search && value && value->is_null()) return {};
	if (!value || !value->is_string()) {
		if (!is_search) {
			add_wrong_type("string", value, path);
			return {};
		}
		const auto wrong = [&](const char* expected) {
			return Json::array({ Json::object({ { "expected", expected }, { "code", "invalid_type" }, { "path", Json::array() },
				{ "message", std::string("Invalid input: expected ") + expected + ", received " + type_name(value) } }) });
		};
		add({ { "code", "invalid_union" }, { "errors", Json::array({ wrong("string"), wrong("null") }) } }, path, "Invalid input");
		++fatal_count_;
		return {};
	}
	const std::string text(portus::ecma_trim(value->as_string()));
	const std::optional<net::WebUrl> parsed = net::parse_web_url(text);
	if (!parsed) add({ { "code", "invalid_format" }, { "format", "url" } }, path, "Invalid URL");
	else if (!net::is_http(*parsed)) add_custom(path, "http(s) URL required");
	if (is_search && text.find("{query}") == std::string::npos) add_custom(path, "{query} placeholder required");
	return text;
}

Json Checker::source(const Json& written, const Path& path) {
	if (!written.is_object()) {
		add_wrong_type("object", &written, path);
		return {};
	}
	const int fatal_before = fatal_count_;
	const auto at = [&](const char* key) { return child(path, key); };
	Json out = Json::object();
	out.set("id", name(written.find("id"), at("id"), true));
	out.set("name", name(written.find("name"), at("name"), false));
	out.set("kind", choice(written.find("kind"), at("kind"), { "flyer", "online", "sale" }));
	out.set("pageUrl", url(written.find("pageUrl"), at("pageUrl"), false));
	out.set("searchUrlTemplate", url(written.find("searchUrlTemplate"), at("searchUrlTemplate"), true));
	out.set("shippingMode", choice(written.find("shippingMode"), at("shippingMode"), { "page", "free", "in_store", "flat" }));
	const Json* const flat = written.find("flatShippingYen");
	out.set("flatShippingYen", flat && flat->is_null() ? Json() : integer(flat, at("flatShippingYen"), 0, 1'000'000));
	out.set("enabled", boolean(written.find("enabled"), at("enabled")));
	if (fatal_count_ == fatal_before && out.at("shippingMode").as_string() == "flat" && out.at("flatShippingYen").is_null()) {
		add_custom(at("flatShippingYen"), "flat shipping amount required");
	}
	return out;
}

Json Checker::sources(const Json* value, const Path& path) {
	if (!value || !value->is_array()) {
		add_wrong_type("array", value, path);
		return {};
	}
	Json out = Json::array();
	for (std::size_t i = 0; i < value->items().size(); ++i) out.push_back(source(value->items()[i], child(path, i)));
	if (value->items().size() > kMaxSources) add_size("array", true, kMaxSources, path, "have <=" + std::to_string(kMaxSources) + " items");
	return out;
}

void Checker::unique_ids(const Json& sources) {
	std::set<std::string> ids;
	for (std::size_t i = 0; i < sources.items().size(); ++i) {
		if (!ids.insert(sources.items()[i].at("id").as_string()).second) add_custom({ "sources", i, "id" }, "duplicate source id");
	}
}

Json Checker::config(const Json& written) {
	if (!written.is_object()) {
		add_wrong_type("object", &written, {});
		return {};
	}
	Json out = Json::object();
	const Json* const version = written.find("defaultsVersion");
	out.set("defaultsVersion", version ? integer(version, { "defaultsVersion" }, 0, kDefaultsVersion) : Json(0));
	out.set("enabled", boolean(written.find("enabled"), { "enabled" }));
	out.set("refreshHour", integer(written.find("refreshHour"), { "refreshHour" }, 0, 23));
	out.set("maxItemsPerSource", integer(written.find("maxItemsPerSource"), { "maxItemsPerSource" }, 1, 20));
	out.set("sources", sources(written.find("sources"), { "sources" }));
	if (fatal_count_ == 0) unique_ids(out.at("sources"));
	return out;
}

}

CheckedConfig check_config(const Json& written) {
	Checker checker;
	Json config = checker.config(written);
	return { std::move(config), checker.take_issues() };
}

}
