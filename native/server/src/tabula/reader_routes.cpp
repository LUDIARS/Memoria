// Domain: tabula-integration
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <string_view>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "net/known_service.hpp"
#include "tabula/connection.hpp"
#include "tabula/local_access.hpp"
#include "tabula/routes.hpp"

namespace memoria::server::tabula {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kMaxSafeInteger = 9007199254740991;

struct Reader {
	EnvLookup env;
	runtime::StopFlag stop;

	[[nodiscard]] Json download(const std::string& path) const {
		constexpr int kTimeoutMs = 9'000;		//画面とほかのサービスは 10 秒で諦めるので、それより先に答える
		constexpr std::size_t kMaxAnswerBytes = 32 * 1024 * 1024;
		const Connection connection = find_connection(env);
		const portus::FetchResponse response = net::call_service({
			.url = connection.base.href() + (connection.is_local ? "api/local/memoria/" : "api/memoria/") + path, .headers = request_headers(connection, Purpose::read, env), .body = std::nullopt,
			.timeout_ms = kTimeoutMs, .max_answer_bytes = kMaxAnswerBytes,
		}, stop);
		if (!response.ok()) throw std::runtime_error("Tabula の取得に失敗しました (" + std::to_string(response.status) + ")");
		return net::service_json(response);
	}
};

Reply list_pages(const Reader& reader, const RequestContext& ctx) {
	constexpr std::size_t kMaxQueryUnits = 200;
	const double offset = js::to_number(Json(ctx.query_first("offset").value_or("0")));
	if (!(offset >= 0 && offset <= kMaxSafeInteger) || offset != std::floor(offset)) return http::error_reply("invalid offset", 400);
	const lapilli::url::QueryList params{ { "offset", js::to_string(Json(offset)) }, { "q", js::slice_units(ctx.query_first("q").value_or(""), kMaxQueryUnits) } };
	return http::json_reply(reader.download("pages?" + lapilli::url::serialize_query(params)));
}

bool is_page_id(std::string_view id) {
	constexpr std::size_t kMaxLength = 100;
	return !id.empty() && id.size() <= kMaxLength && std::ranges::all_of(id, [](char one) {
		return (one >= 'a' && one <= 'z') || (one >= 'A' && one <= 'Z') || (one >= '0' && one <= '9') || one == '_' || one == '-';
	});
}

Reply open_page(const Reader& reader, const RequestContext& ctx) {
	const std::string id = http::text_param(ctx, "id");
	return is_page_id(id) ? http::json_reply(reader.download("pages/" + id)) : http::error_reply("invalid id", 400);
}

Reply place(const EnvLookup& env) {
	const Connection connection = find_connection(env);
	return http::json_reply(Json::object({ { "url", connection.is_local ? local_browser_path() : connection.browser.href() }, { "mode", connection.is_local ? "local" : "shared" } }));
}

}

http::Routes failures_to_502(http::Routes routes) {
	for (portus::RouteDef& route : routes) {
		route.handler = [inner = std::move(route.handler)](RequestContext& ctx) {
			try {
				return inner(ctx);
			} catch (const runtime::Stopped&) {
				return http::error_reply("stopping", 503);
			} catch (const std::exception& error) {
				return http::error_reply(error.what(), 502);
			}
		};
	}
	return routes;
}

http::Routes reader_routes(const EnvLookup& env, const runtime::StopFlag& stop) {
	const Reader reader{ env, stop };
	http::Routes routes = local_only_with_links(env, failures_to_502({ { "GET", "/api/tabula", [env](RequestContext&) { return place(env); } } }));
	http::append(routes, local_only(env, failures_to_502({
		{ "GET", "/api/tabula/pages", [reader](RequestContext& ctx) { return list_pages(reader, ctx); } },
		{ "GET", "/api/tabula/pages/{id}", [reader](RequestContext& ctx) { return open_page(reader, ctx); } },
	})));
	return routes;
}

}
