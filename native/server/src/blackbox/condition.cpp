// Domain: concordia-integration
#include "blackbox/condition.hpp"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "js/coerce.hpp"

namespace memoria::server::blackbox {

using portus::Json;

namespace {

constexpr int kMaxDepth = 8;
constexpr std::string_view kComparisons[] = { ">", ">=", "<", "<=", "==", "!=" };

[[noreturn]] void refuse(const std::string& reason) {
	throw std::runtime_error(reason);
}

bool compare(const Json* actual, std::string_view comparison, const Json& expected) {
	if (!actual) return false;
	if (comparison == "==") return *actual == expected;
	if (comparison == "!=") return *actual != expected;
	//大小は数どうしにしか意味がない
	if (!actual->is_number() || !expected.is_number()) return false;
	const double a = actual->as_number();
	const double b = expected.as_number();
	if (comparison == ">") return a > b;
	if (comparison == ">=") return a >= b;
	if (comparison == "<") return a < b;
	return comparison == "<=" && a <= b;
}

std::string checked_feature(const Json& condition, const char* op) {
	const Json& feature = condition.at("feature");
	if (!feature.is_string()) refuse(std::string(op) + ".feature must be string");
	return feature.as_string();
}

Json checked_list(const Json& condition) {
	Json values = Json::array();
	if (condition.at("values").items().empty()) refuse("in.values must be non-empty array");
	for (const Json& value : condition.at("values").items()) {
		if (!value.is_string() && !value.is_number()) refuse("in.values must be string|number");
		values.push_back(value);
	}
	return values;
}

const Json& checked_comparison(const Json& condition) {
	const Json& comparison = condition.at("cmp");
	if (!comparison.is_string() || std::ranges::find(kComparisons, comparison.as_string()) == std::end(kComparisons)) refuse("cmp.cmp must be one of >,>=,<,<=,==,!=");
	return comparison;
}

Json checked_at(const Json* value, int depth) {
	if (depth > kMaxDepth) refuse("condition nested too deep (max 8)");
	if (!value || (!value->is_object() && !value->is_array())) refuse("condition must be an object");
	const Json* op = value->find("op");
	const std::string name = op ? js::to_string(*op) : "undefined";
	if (op && !op->is_string()) refuse("unknown condition op: " + name);
	if (name == "and" || name == "or") {
		if (value->at("clauses").items().empty()) refuse(name + " needs non-empty clauses");
		Json clauses = Json::array();
		for (const Json& clause : value->at("clauses").items()) clauses.push_back(checked_at(&clause, depth + 1));
		return Json::object({ { "op", name }, { "clauses", std::move(clauses) } });
	}
	if (name == "not") return Json::object({ { "op", name }, { "clause", checked_at(value->find("clause"), depth + 1) } });
	if (name == "in") {
		std::string feature = checked_feature(*value, "in");
		return Json::object({ { "op", name }, { "feature", std::move(feature) }, { "values", checked_list(*value) } });
	}
	if (name == "cmp") {
		std::string feature = checked_feature(*value, "cmp");
		const Json& comparison = checked_comparison(*value);
		const Json& expected = value->at("value");
		if (!expected.is_number() && !expected.is_string() && !expected.is_bool()) refuse("cmp.value must be number|string|boolean");
		return Json::object({ { "op", name }, { "feature", std::move(feature) }, { "cmp", comparison }, { "value", expected } });
	}
	refuse("unknown condition op: " + name);
}

std::string joined(const Json& values, std::string_view separator, std::string (*text_of)(const Json&)) {
	std::string out;
	bool is_first = true;
	for (const Json& value : values.items()) {
		if (!is_first) out += separator;
		out += text_of(value);
		is_first = false;
	}
	return out;
}

}

bool evaluate(const Json& condition, const Json& features) {
	const std::string& op = condition.at("op").as_string();
	const auto holds = [&](const Json& clause) { return evaluate(clause, features); };
	if (op == "and") return std::ranges::all_of(condition.at("clauses").items(), holds);
	if (op == "or") return std::ranges::any_of(condition.at("clauses").items(), holds);
	if (op == "not") return !evaluate(condition.at("clause"), features);
	const Json* actual = features.find(condition.at("feature").as_string());
	if (op == "in") return actual && std::ranges::find(condition.at("values").items(), *actual) != condition.at("values").items().end();
	return op == "cmp" && compare(actual, condition.at("cmp").as_string(), condition.at("value"));
}

Json checked_condition(const Json* value) {
	return checked_at(value, 0);
}

std::string describe_condition(const Json& condition) {
	const std::string& op = condition.at("op").as_string();
	if (op == "and") return joined(condition.at("clauses"), " かつ ", describe_condition);
	if (op == "or") return "(" + joined(condition.at("clauses"), " または ", describe_condition) + ")";
	if (op == "not") return "NOT(" + describe_condition(condition.at("clause")) + ")";
	const std::string& feature = condition.at("feature").as_string();
	if (op == "in") return feature + " ∈ {" + joined(condition.at("values"), ", ", js::to_string) + "}";
	if (op == "cmp") return feature + " " + condition.at("cmp").as_string() + " " + js::to_string(condition.at("value"));
	return "?";
}

}
