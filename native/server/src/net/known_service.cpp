#include "net/known_service.hpp"

#include <cstddef>

#include <portus/text.hpp>

namespace memoria::server::net {

namespace {

constexpr std::size_t kMaxAnswerBytes = 4 * 1024 * 1024;

}

std::string service_base(const EnvLookup& env, const char* name, const char* official) {
	std::string base = env(name).value_or("");
	while (!base.empty() && base.back() == '/') base.pop_back();
	return base.empty() ? official : base;
}

portus::FetchResponse call_service(const ServiceCall& call, const runtime::StopFlag& stop) {
	portus::FetchRequest request;
	request.headers = call.headers;
	if (call.body) {
		request.method = "POST";
		request.headers.emplace_back("Content-Type", "application/json");
		request.body = call.body->dump();
	}
	request.timeout_ms = call.timeout_ms;
	request.max_response_bytes = kMaxAnswerBytes;
	request.cancel = stop;
	try {
		return portus::fetch(call.url, request);
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	}
}

portus::Json service_json(const portus::FetchResponse& response) {
	return portus::Json::parse(portus::utf8_decode_lossy(response.body));
}

}
