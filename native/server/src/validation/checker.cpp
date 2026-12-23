#include "validation/checker.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include <portus/text.hpp>

#include "net/web_url.hpp"

namespace memoria::server::validation {

using portus::Json;

namespace {

constexpr double kMaxSafeInteger = 9007199254740991.0;
constexpr const char* kIdPattern = "/^[a-zA-Z0-9_-]+$/";

const char* type_name(const Json* value) {
	if (!value) return "undefined";
	if (value->is_null()) return "null";
	if (value->is_bool()) return "boolean";
	if (value->is_number()) return "number";
	if (value->is_string()) return "string";
	return value->is_array() ? "array" : "object";
}

}

std::size_t character_count(std::string_view utf8) {
	return static_cast<std::size_t>(std::ranges::count_if(utf8, [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

Path child(Path path, Json key) {
	path.push_back(std::move(key));
	return path;
}

void Checker::add(Json::Object issue, const Path& path, std::string message) {
	issue.emplace_back("path", Json(Json::Array(path)));
	issue.emplace_back("message", std::move(message));
	issues_.push_back(Json::from_members(std::move(issue)));
}

void Checker::add_wrong_type(const char* expected, const Json* value, const Path& path) {
	add({ { "expected", expected }, { "code", "invalid_type" } }, path, std::string("Invalid input: expected ") + expected + ", received " + type_name(value));
	++fatal_count_;
}

void Checker::add_size(const char* origin, bool is_too_big, double limit, const Path& path, const std::string& expected) {
	add({ { "origin", origin }, { "code", is_too_big ? "too_big" : "too_small" }, { is_too_big ? "maximum" : "minimum", limit }, { "inclusive", true } }, path,
		std::string(is_too_big ? "Too big" : "Too small") + ": expected " + origin + " to " + expected);
}

void Checker::add_too_big(const char* origin, std::size_t limit, const char* unit, const Path& path) {
	add_size(origin, true, static_cast<double>(limit), path, "have <=" + std::to_string(limit) + " " + unit);
}

void Checker::add_custom(const Path& path, const char* message) {
	add({ { "code", "custom" } }, path, message);
}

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

Json Checker::name(const Json* value, const Path& path, std::size_t max_characters, bool is_id) {
	if (!value || !value->is_string()) {
		add_wrong_type("string", value, path);
		return {};
	}
	const std::string text(portus::ecma_trim(value->as_string()));
	if (text.empty()) add_size("string", false, 1, path, "have >=1 characters");
	if (character_count(text) > max_characters) add_size("string", true, static_cast<double>(max_characters), path, "have <=" + std::to_string(max_characters) + " characters");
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

Json Checker::web_url(const Json* value, const Path& path) {
	if (!value || !value->is_string()) {
		add_wrong_type("string", value, path);
		return {};
	}
	const std::string text(portus::ecma_trim(value->as_string()));
	const std::optional<net::WebUrl> parsed = net::parse_web_url(text);
	if (!parsed) add({ { "code", "invalid_format" }, { "format", "url" } }, path, "Invalid URL");
	else if (!net::is_http(*parsed)) add_custom(path, "http(s) URL required");
	return text;
}

bool Checker::is_neither_string_nor_null(const Json* value, const Path& path) {
	if (value && (value->is_string() || value->is_null())) return false;
	const auto wrong = [&](const char* expected) {
		return Json::array({ Json::object({ { "expected", expected }, { "code", "invalid_type" }, { "path", Json::array() },
			{ "message", std::string("Invalid input: expected ") + expected + ", received " + type_name(value) } }) });
	};
	add({ { "code", "invalid_union" }, { "errors", Json::array({ wrong("string"), wrong("null") }) } }, path, "Invalid input");
	++fatal_count_;
	return true;
}

}
