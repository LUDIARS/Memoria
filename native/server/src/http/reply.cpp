// Domain: http-api
#include "http/reply.hpp"

#include <utility>

#include <portus/util.hpp>

namespace memoria::server::http {

portus::Reply json_reply(const portus::Json& data, int status) {
	return portus::Reply(status, data.dump(), { { "content-type", "application/json" } });
}

portus::Reply error_reply(std::string_view message, int status) {
	return json_reply(portus::Json::object({ { "error", portus::Json(message) } }), status);
}

portus::Reply text_reply(std::string body, int status) {
	return portus::Reply(status, std::move(body), { { "content-type", "text/plain; charset=UTF-8" } });
}

portus::Reply not_found_reply() {
	return text_reply("404 Not Found", 404);
}

portus::Reply internal_error_reply() {
	return text_reply("Internal Server Error", 500);
}

portus::Reply payload_too_large_reply() {
	return portus::Reply(413, "Payload Too Large", { { "content-type", "text/plain;charset=UTF-8" } });
}

void set_header(portus::Reply& reply, std::string_view name, std::string value) {
	for (auto& [existing, current] : reply.headers) {
		if (portus::to_lower(existing) != name) continue;
		current = std::move(value);
		return;
	}
	reply.headers.emplace_back(std::string(name), std::move(value));
}

}
