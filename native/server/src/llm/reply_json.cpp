#include "llm/reply_json.hpp"

#include <optional>
#include <stdexcept>

#include <portus/text.hpp>

namespace memoria::server::llm {

using portus::Json;

namespace {

std::string_view without_fence(std::string_view reply) {
	constexpr std::string_view kFence = "```";
	constexpr std::string_view kLanguage = "json";
	std::string_view text = portus::ecma_trim(reply);
	if (text.size() < kFence.size() * 2 || !text.starts_with(kFence) || !text.ends_with(kFence)) return text;
	text = text.substr(kFence.size(), text.size() - kFence.size() * 2);
	if (text.starts_with(kLanguage)) text.remove_prefix(kLanguage.size());
	return portus::ecma_trim(text);
}

//最初の ``` から次の ``` までの中身
std::optional<std::string_view> first_fenced(std::string_view reply) {
	constexpr std::string_view kFence = "```";
	const std::size_t open = reply.find(kFence);
	if (open == std::string_view::npos) return std::nullopt;
	const std::size_t start = open + kFence.size();
	const std::size_t close = reply.find(kFence, start);
	if (close == std::string_view::npos) return std::nullopt;
	return reply.substr(start, close - start);
}

}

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

Json parse_fenced(std::string_view reply) {
	const std::string_view text = json_part(without_fence(reply));
	return text == "null" ? Json() : parse_json(text);
}

Json find_json_array(std::string_view reply) {
	const std::string_view text = first_fenced(reply).value_or(reply);
	const std::size_t first = text.find('[');
	const std::size_t last = text.rfind(']');
	if (first == std::string_view::npos || last == std::string_view::npos || last <= first) return Json::array();
	try {
		return Json::parse(text.substr(first, last - first + 1));
	} catch (const portus::JsonError&) {
		return Json::array();
	}
}

}
