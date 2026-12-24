// Domain: plugin-framework
#include "arguments.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <lapilli/url.hpp>

namespace memoria::mcp {

using portus::Json;

namespace {

constexpr const char* kSchemaVersion = "http://json-schema.org/draft-07/schema#";

const char* type_name(const Json& value) {
	if (value.is_null()) return "null";
	if (value.is_bool()) return "boolean";
	if (value.is_number()) return "number";
	if (value.is_string()) return "string";
	return value.is_array() ? "array" : "object";
}

Json schema_of(const Argument& argument) {
	Json out = Json::object();
	switch (argument.type) {
	case ArgumentType::text:
		out.set("type", "string");
		if (argument.must_not_be_empty) out.set("minLength", 1);
		if (!argument.choices.empty()) out.set("enum", Json(Json::Array(argument.choices.begin(), argument.choices.end())));
		break;
	case ArgumentType::web_address:
		out.set("type", "string");
		out.set("format", "uri");
		break;
	case ArgumentType::integer:
		out.set("type", "integer");
		out.set("exclusiveMinimum", 0);
		if (argument.max) out.set("maximum", *argument.max);
		break;
	case ArgumentType::boolean: out.set("type", "boolean"); break;
	case ArgumentType::object:
		out.set("type", "object");
		out.set("additionalProperties", Json::object());
		break;
	}
	if (!argument.description.empty()) out.set("description", argument.description);
	return out;
}

std::string choices_text(const std::vector<std::string>& choices) {
	std::string out;
	for (const std::string& choice : choices) out += (out.empty() ? "'" : " | '") + choice + "'";
	return out;
}

std::vector<std::string> problems_of_text(const Argument& argument, const Json& value) {
	if (!argument.choices.empty()) {
		if (!value.is_string()) return { "Expected " + choices_text(argument.choices) + ", received " + type_name(value) };
		if (std::ranges::find(argument.choices, value.as_string()) != argument.choices.end()) return {};
		return { "Invalid enum value. Expected " + choices_text(argument.choices) + ", received '" + value.as_string() + "'" };
	}
	if (!value.is_string()) return { std::string("Expected string, received ") + type_name(value) };
	if (argument.must_not_be_empty && value.as_string().empty()) return { "String must contain at least 1 character(s)" };
	if (argument.type == ArgumentType::web_address && !lapilli::url::parse(value.as_string())) return { "Invalid url" };
	return {};
}

std::vector<std::string> problems_of_integer(const Argument& argument, const Json& value) {
	if (!value.is_number()) return { std::string("Expected number, received ") + type_name(value) };
	const double number = value.as_number();
	std::vector<std::string> problems;
	if (std::trunc(number) != number) problems.emplace_back("Expected integer, received float");
	if (number <= 0) problems.emplace_back("Number must be greater than 0");
	if (argument.max && number > *argument.max) problems.push_back("Number must be less than or equal to " + std::to_string(*argument.max));
	return problems;
}

std::vector<std::string> problems_of(const Argument& argument, const Json* value) {
	if (!value) return argument.is_required ? std::vector<std::string>{ "Required" } : std::vector<std::string>{};
	switch (argument.type) {
	case ArgumentType::text:
	case ArgumentType::web_address: return problems_of_text(argument, *value);
	case ArgumentType::integer: return problems_of_integer(argument, *value);
	case ArgumentType::boolean:
		if (!value->is_bool()) return { std::string("Expected boolean, received ") + type_name(*value) };
		return {};
	case ArgumentType::object:
		if (!value->is_object()) return { std::string("Expected object, received ") + type_name(*value) };
		return {};
	}
	return {};
}

}

Json schema_of(const std::vector<Argument>& arguments) {
	if (arguments.empty()) return Json::object({ { "$schema", kSchemaVersion }, { "type", "object" }, { "properties", Json::object() } });
	Json properties = Json::object();
	Json required = Json::array();
	for (const Argument& argument : arguments) {
		properties.set(argument.name, schema_of(argument));
		if (argument.is_required) required.push_back(argument.name);
	}
	Json out = Json::object({ { "type", "object" }, { "properties", std::move(properties) } });
	if (!required.items().empty()) out.set("required", std::move(required));
	out.set("additionalProperties", false);
	out.set("$schema", kSchemaVersion);
	return out;
}

std::string find_problems(const std::vector<Argument>& arguments, const Json* given) {
	if (!given) return arguments.empty() ? "Invalid input: expected object, received undefined" : "Required";
	std::string out;
	for (const Argument& argument : arguments) {
		for (const std::string& problem : problems_of(argument, given->find(argument.name))) out += (out.empty() ? "" : "\n") + problem + " at " + argument.name;
	}
	return out;
}

}
