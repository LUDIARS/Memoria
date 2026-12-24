// Domain: plugin-framework
#include "memoria_client.hpp"

#include <optional>
#include <stdexcept>
#include <utility>

#include <lapilli/url.hpp>
#include <memoria/shared/env.hpp>
#include <portus/net.hpp>
#include <portus/text.hpp>

#include "js/text.hpp"

namespace memoria::mcp {

using portus::Json;

namespace {

//URL の保存は、本体がページを取り終わるまで返らない
constexpr int kTimeoutMs = 120'000;
constexpr std::size_t kMaxAnswerBytes = 256 * 1024 * 1024;		//しおりの一覧は全部が一度に届く
constexpr std::size_t kMaxReasonUnits = 200;

portus::FetchResponse send(const std::string& url, portus::FetchRequest request) {
	const std::optional<lapilli::url::Url> target = lapilli::url::parse(url);
	if (!target) throw std::runtime_error("Failed to parse URL from " + url);
	request.timeout_ms = kTimeoutMs;
	request.max_response_bytes = kMaxAnswerBytes;
	return portus::fetch(target->href(), request);
}

Json read_json(const portus::FetchResponse& response) {
	const std::string text = portus::utf8_decode_lossy(response.body);
	if (!response.ok()) throw std::runtime_error("Memoria " + std::to_string(response.status) + ": " + server::js::slice_units(text, kMaxReasonUnits));
	return Json::parse(text);
}

}

MemoriaClient::MemoriaClient(std::string base) : base_(std::move(base)) {
	while (base_.ends_with('/')) base_.pop_back();
}

Json MemoriaClient::get(const std::string& path) const {
	return read_json(send(base_ + path, {}));
}

Json MemoriaClient::post(const std::string& path, const Json& body) const {
	portus::FetchRequest request;
	request.method = "POST";
	request.headers = { { "Content-Type", "application/json" } };
	request.body = body.dump();
	return read_json(send(base_ + path, std::move(request)));
}

std::string MemoriaClient::get_text(const std::string& path) const {
	const portus::FetchResponse response = send(base_ + path, {});
	if (!response.ok()) throw std::runtime_error("Memoria " + std::to_string(response.status));
	return portus::utf8_decode_lossy(response.body);
}

std::string memoria_url() {
	return shared::read_env("MEMORIA_URL").value_or("http://localhost:5180");
}

}
