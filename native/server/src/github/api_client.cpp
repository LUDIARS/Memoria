// Domain: github-access
#include "github/api_client.hpp"

#include <optional>
#include <stdexcept>

#include "net/web_url.hpp"

namespace memoria::server::github {

namespace {

constexpr const char* kPublicApi = "https://api.github.com";
constexpr int kMaxRedirects = 5;

using Clock = std::chrono::steady_clock;

int remaining_ms(Clock::time_point deadline) {
	const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - Clock::now());
	if (left.count() <= 0) throw std::runtime_error("GitHub: timed out");
	return static_cast<int>(left.count());
}

}

std::string api_base(const EnvLookup& env) {
	std::string base = env("MEMORIA_GITHUB_API_BASE").value_or("");
	while (!base.empty() && base.back() == '/') base.pop_back();
	return base.empty() ? kPublicApi : base;
}

portus::FetchResponse get(const ApiClient& client, const std::string& path, Clock::time_point deadline) {
	std::optional<net::WebUrl> target = net::parse_web_url(client.base + path);
	if (!target || !net::is_http(*target)) throw std::runtime_error("GitHub: cannot read the address of the repository");
	const std::string origin = target->origin();
	for (int hops = 0;; ++hops) {
		portus::FetchRequest request;
		request.headers = { { "Accept", "application/vnd.github+json" }, { "X-GitHub-Api-Version", "2022-11-28" }, { "User-Agent", client.user_agent } };
		if (!client.token.empty()) request.headers.emplace_back("Authorization", "Bearer " + client.token);
		request.timeout_ms = remaining_ms(deadline);
		request.return_redirects = true;
		request.cancel = client.stop;
		portus::FetchResponse response = portus::fetch(target->href(), request);
		const std::optional<std::string> location = response.headers.combined("location");
		if (response.status < 300 || response.status >= 400 || !location || hops == kMaxRedirects) return response;
		std::optional<net::WebUrl> next = net::resolve_web_url(*location, *target);
		if (!next || next->origin() != origin) return response;
		target = std::move(next);
	}
}

}
