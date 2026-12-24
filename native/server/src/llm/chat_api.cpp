// Domain: ai-hub
#include "llm/chat_api.hpp"

#include <stdexcept>

#include <portus/json.hpp>
#include <portus/net.hpp>
#include <portus/text.hpp>

#include "js/text.hpp"

namespace memoria::server::llm {

using portus::Json;

namespace {

constexpr double kTemperature = 0.4;
constexpr std::size_t kErrorUnits = 400;

//相手が失敗の本文に鍵を写して返しても、履歴やログに残さない
std::string without_key(std::string text, const std::string& key) {
	if (key.empty()) return text;
	for (std::size_t at = text.find(key); at != std::string::npos; at = text.find(key, at)) text.replace(at, key.size(), "***");
	return text;
}

portus::FetchResponse send(const ChatApiRequest& request, const Json& body) {
	portus::FetchRequest fetch;
	fetch.method = "POST";
	fetch.headers = { { "Content-Type", "application/json" } };
	if (!request.api_key.empty()) fetch.headers.emplace_back("Authorization", "Bearer " + request.api_key);
	fetch.body = body.dump();
	fetch.timeout_ms = request.timeout_ms;
	fetch.cancel = request.stop;
	try {
		return portus::fetch(chat_completions_url(request.base_url), fetch);
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	} catch (const std::exception& error) {
		throw std::runtime_error(request.label + ": " + error.what());
	}
}

}

std::string chat_completions_url(std::string base_url) {
	while (!base_url.empty() && base_url.back() == '/') base_url.pop_back();
	return base_url + "/chat/completions";
}

std::string call_chat_api(const ChatApiRequest& request) {
	Json body = Json::object({
		{ "model", request.model },
		{ "messages", Json::array({ Json::object({ { "role", "user" }, { "content", request.prompt } }) }) },
		{ "temperature", kTemperature },
	});
	if (request.max_tokens) body.set("max_tokens", *request.max_tokens);

	const portus::FetchResponse response = send(request, body);
	const std::string text = portus::utf8_decode_lossy(response.body);
	if (!response.ok()) {
		throw std::runtime_error(request.label + " " + std::to_string(response.status) + ": " + js::slice_units(without_key(text, request.api_key), kErrorUnits));
	}
	try {
		const Json data = Json::parse(text);
		const auto& choices = data.at("choices").items();
		return choices.empty() ? "" : choices.front().at("message").at("content").as_string();
	} catch (const portus::JsonError& error) {
		throw std::runtime_error(request.label + ": response is not JSON: " + error.what());
	}
}

}
