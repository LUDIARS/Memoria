#include "llm/reply_json.hpp"

#include <stdexcept>

#include <portus/text.hpp>

namespace memoria::server::llm {

using portus::Json;

std::string_view json_part(std::string_view reply) {
	const std::string_view text = portus::ecma_trim(reply);
	const std::size_t first = text.find('{');
	const std::size_t last = text.rfind('}');
	if (first == std::string_view::npos || last == std::string_view::npos || last <= first) return text;
	return text.substr(first, last - first + 1);
}

Json parse_json(std::string_view text) {
	//「AI を使わない」設定の返事は空になる。よく出るので Node 版と同じ文面にする
	if (text.empty()) throw std::runtime_error("Unexpected end of JSON input");
	Json value = Json::parse(text);
	if (value.is_null()) throw std::runtime_error("null");
	return value;
}

}
