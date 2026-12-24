// Domain: tendentia-link
#include "tendentia/routes.hpp"

#include <exception>
#include <optional>
#include <string>

#include "http/reply.hpp"
#include "js/coerce.hpp"
#include "net/known_service.hpp"
#include "net/web_url.hpp"
#include "tendentia/overview.hpp"

namespace memoria::server::tendentia {

using portus::Json;

namespace {

//環境変数の URL の、http://名前:番号 まで
std::optional<std::string> origin_in(const EnvLookup& env, const char* name) {
	const std::optional<net::WebUrl> url = net::parse_web_url(env(name).value_or(""));
	return url && net::is_http(*url) ? std::optional(url->origin()) : std::nullopt;
}

Json unavailable(const std::optional<std::string>& open_url, const std::string& reason) {
	return Json::object({ { "available", false }, { "openUrl", open_url ? Json(*open_url) : Json() }, { "reason", reason } });
}

Json load_summary(const EnvLookup& env, const runtime::StopFlag& stop) {
	const std::optional<std::string> base = origin_in(env, "TENDENTIA_URL");
	const std::optional<std::string> written = origin_in(env, "TENDENTIA_PUBLIC_URL");
	const std::optional<std::string> open_url = written ? written : base;
	if (!base) return unavailable(open_url, "Tendentia の接続先 (TENDENTIA_URL) が設定されていません");
	try {
		const portus::FetchResponse response = net::call_service({ .url = *base + "/api/trend-crawler/overview", .headers = {}, .body = std::nullopt }, stop);
		if (!response.ok()) return unavailable(open_url, "Tendentia が HTTP " + std::to_string(response.status) + " を返しました");
		const Json body = net::service_json(response);
		return Json::object({ { "available", true }, { "openUrl", *open_url }, { "summary", summarize_overview(js::property(body, "overview")) } });
	} catch (const std::exception& error) {
		return unavailable(open_url, std::string("Tendentia に接続できません (") + error.what() + ")");
	}
}

}

http::Routes routes(const EnvLookup& env, const runtime::StopFlag& stop) {
	return {
		portus::RouteDef("GET", "/api/tendentia/summary", [env, stop](portus::RequestContext&) {
			try {
				return http::json_reply(load_summary(env, stop));
			} catch (const runtime::Stopped&) {
				return http::error_reply("stopping", 503);
			}
		}),
	};
}

}
