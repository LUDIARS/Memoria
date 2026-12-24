// Domain: tabula-integration
#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>

#include <portus/net.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "http/reply.hpp"
#include "http/request_path.hpp"
#include "net/web_url.hpp"
#include "tabula/connection.hpp"
#include "tabula/local_access.hpp"
#include "tabula/routes.hpp"

namespace memoria::server::tabula {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::string_view kPrefix = "/tabula/";
constexpr std::string_view kSessionPath = "api/session";
constexpr std::size_t kMaxRequestBytes = 12 * 1024 * 1024;
constexpr std::size_t kMaxAnswerBytes = 64 * 1024 * 1024;
constexpr int kTimeoutMs = 9'000;		//画面とほかのサービスは 10 秒で諦めるので、それより先に答える
constexpr const char* kEditorPolicy = "default-src 'self'; script-src 'self'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; connect-src 'self'; frame-src 'self'; frame-ancestors 'self'; "
	"object-src 'none'; base-uri 'self'; form-action 'self'";
//取り込んだページの写しは信用できない HTML なので、台本も通信もさせない
constexpr const char* kSnapshotPolicy = "sandbox; default-src 'none'; style-src 'unsafe-inline'; img-src data:; form-action 'none'; base-uri 'none'";

bool is_name(std::string_view text) {
	return !text.empty() && std::ranges::all_of(text, [](char one) { return (one >= 'a' && one <= 'z') || (one >= 'A' && one <= 'Z') || (one >= '0' && one <= '9') || one == '_' || one == '-'; });
}

bool is_number(std::string_view text) {
	return !text.empty() && std::ranges::all_of(text, [](char one) { return one >= '0' && one <= '9'; });
}

//編集画面の HTML・JS・CSS
bool is_editor_file(std::string_view path) {
	if (path.empty() || path == "index.html") return true;
	const std::size_t dot = path.rfind('.');
	return dot != std::string_view::npos && is_name(path.substr(0, dot)) && (path.substr(dot) == ".js" || path.substr(dot) == ".css");
}

//文書の API: pages、pages/<番号>、pages/<番号>/{snapshot,history,history/<番号>,comments,comments/<番号>}。終わりの / は 1 つまで
bool is_page_api(std::string_view path) {
	constexpr std::string_view kPages = "api/local/pages";
	if (!path.starts_with(kPages)) return false;
	path.remove_prefix(kPages.size());
	if (path.ends_with('/')) path.remove_suffix(1);
	if (path.empty()) return true;
	const std::vector<std::string> parts = portus::split(path, '/');		//頭は空
	if (parts.size() < 2 || parts.size() > 4 || !parts[0].empty() || !is_name(parts[1])) return false;
	if (parts.size() == 2) return true;
	if (parts.size() == 3) return parts[2] == "snapshot" || parts[2] == "history" || parts[2] == "comments";
	return (parts[2] == "history" && is_number(parts[3])) || (parts[2] == "comments" && is_name(parts[3]));
}

bool is_reading(std::string_view method) {
	return method == "GET" || method == "HEAD";
}

bool is_allowed(std::string_view path, std::string_view method) {
	if (is_reading(method) && (is_editor_file(path) || path == kSessionPath)) return true;
	return (is_reading(method) || method == "POST" || method == "PUT" || method == "DELETE") && is_page_api(path);
}

//?workspace= を local に固定したもの
std::string local_query(const std::string& search) {
	lapilli::url::QueryList params = lapilli::url::parse_query(search);
	const auto is_workspace = [](const auto& one) { return one.first == "workspace"; };
	const auto first = std::ranges::find_if(params, is_workspace);
	if (first == params.end()) {
		params.emplace_back("workspace", "local");
	} else {
		first->second = "local";
		params.erase(std::remove_if(first + 1, params.end(), is_workspace), params.end());
	}
	return "?" + lapilli::url::serialize_query(params);
}

std::string upstream_url(const Connection& connection, const std::string& path, const RequestContext& ctx) {
	const std::optional<net::WebUrl> written = net::parse_web_url("http://localhost/?" + ctx.raw_query);
	const std::string search = written ? written->search : "";
	return connection.base.href() + path + (path == kSessionPath ? local_query(search) : search);
}

//ブラウザの鍵や Cookie は渡さない。出所は Memoria が確かめたので、Tabula 自身の番地にする
portus::HeaderList upstream_headers(const Connection& connection, const RequestContext& ctx) {
	portus::HeaderList headers{ { "Origin", connection.base.origin() } };
	for (const char* const name : { "content-type", "if-match" }) {
		if (const std::optional<std::string> value = ctx.headers.combined(name); value && !value->empty()) headers.emplace_back(name, *value);
	}
	return headers;
}

std::optional<portus::FetchResponse> ask(const std::string& url, portus::FetchRequest request) {
	try {
		return portus::fetch(url, request);
	} catch (const portus::FetchCancelled&) {
		throw runtime::Stopped{};
	} catch (const portus::FetchError&) {
		return std::nullopt;
	}
}

bool is_snapshot(std::string_view path) {
	return path.ends_with("/snapshot") || path.ends_with("/snapshot/");
}

Reply to_reply(const portus::FetchResponse& response, const std::string& path, std::string_view method) {
	Reply reply(response.status, response.body, { { "cache-control", "no-store" }, { "x-content-type-options", "nosniff" }, { "referrer-policy", "no-referrer" } });
	for (const char* const name : { "content-type", "etag" }) {
		if (const std::optional<std::string> value = response.headers.combined(name); value && !value->empty()) http::set_header(reply, name, *value);
	}
	http::set_header(reply, "content-security-policy", is_snapshot(path) ? kSnapshotPolicy : kEditorPolicy);
	if (path == kSessionPath && method == "GET" && response.ok()) {
		Json session = Json::parse(portus::utf8_decode_lossy(response.body));
		session.set("mode", "local");
		session.set("loginAvailable", false);
		reply.body = session.dump();
	}
	return reply;
}

Reply relay(const EnvLookup& env, const runtime::StopFlag& stop, const RequestContext& ctx) {
	const Connection connection = find_connection(env);
	if (!connection.is_local) return http::error_reply("local_tabula_disabled", 404);
	const std::string path = http::display_path(ctx.path).substr(kPrefix.size());
	if (!is_allowed(path, ctx.method)) return http::error_reply("tabula_route_not_found", 404);
	if (!is_reading(ctx.method) && ctx.headers.combined("origin").value_or("").empty()) return http::error_reply("origin_required", 403);
	portus::FetchRequest request;
	request.method = ctx.method;
	request.headers = upstream_headers(connection, ctx);
	if (!is_reading(ctx.method)) request.body = ctx.body;
	request.timeout_ms = kTimeoutMs;
	request.max_response_bytes = kMaxAnswerBytes;
	request.cancel = stop;
	const std::optional<portus::FetchResponse> response = ask(upstream_url(connection, path, ctx), std::move(request));
	return response ? to_reply(*response, path, ctx.method) : http::error_reply("Tabula に接続できません", 502);
}

}

http::Routes browser_routes(const EnvLookup& env, const runtime::StopFlag& stop) {
	http::Routes routes = {
		{ "GET", "/tabula", [](RequestContext&) {
			Reply reply = http::text_reply("", 302);
			http::set_header(reply, "location", std::string(kPrefix));
			return reply;
		} },
	};
	for (const char* const method : { "GET", "POST", "PUT", "PATCH", "DELETE" }) {
		routes.emplace_back(method, "/tabula/{path:*}", [env, stop](RequestContext& ctx) { return relay(env, stop, ctx); });
		routes.back().with_body_limit(kMaxRequestBytes);
	}
	return local_only(env, failures_to_502(std::move(routes)));
}

}
