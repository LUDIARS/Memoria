// Domain: plugin-framework
#include "hooks/activity_post.hpp"

#include <exception>

#include <portus/net.hpp>

namespace memoria::mcp::hooks {

namespace {

constexpr int kTimeoutMs = 1'000;

}

std::string post_activity(const std::string& base, const portus::Json& event) {
	portus::FetchRequest request;
	request.method = "POST";
	request.headers = { { "Content-Type", "application/json" } };
	request.body = event.dump();
	request.timeout_ms = kTimeoutMs;
	try {
		const portus::FetchResponse response = portus::fetch(base + "/api/activity/event", request);
		return response.ok() ? "" : "HTTP " + std::to_string(response.status);
	} catch (const std::exception& error) {
		return error.what();
	}
}

}
