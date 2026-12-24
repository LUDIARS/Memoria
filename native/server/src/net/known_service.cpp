// Domain: public-web-access
#include "net/known_service.hpp"

#include <portus/text.hpp>

namespace memoria::server::net {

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
	request.max_response_bytes = call.max_answer_bytes;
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
