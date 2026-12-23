#include "http/same_machine.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>

#include <portus/url.hpp>
#include <portus/util.hpp>

namespace memoria::server::http {

namespace {

//中継 (Cloudflare Access など) の向こうで名前ごとに入口の決まりを持つ、公開用の名前 (server/browser-host-config.ts)
constexpr std::string_view kBrowserHosts[] = { "memoria.ai-run-do.com" };

constexpr std::string_view kMappedPrefix = "::ffff:";

bool is_ipv4_loopback(std::string_view address) {
	if (!portus::starts_with(address, "127.")) return false;
	const std::vector<std::string> parts = portus::split(address, '.');
	return parts.size() == 4 && std::all_of(parts.begin(), parts.end(), [](const std::string& part) {
		return !part.empty() && part.size() <= 3 && std::all_of(part.begin(), part.end(), [](char c) { return c >= '0' && c <= '9'; });
	});
}

//IPv4 を IPv6 で包んだ形と、%eth0 のような scope をはがす
std::string normalize_address(std::string_view address) {
	std::string out = portus::to_lower(address);
	if (portus::starts_with(out, kMappedPrefix)) out.erase(0, kMappedPrefix.size());
	return out.substr(0, out.find('%'));
}

bool is_loopback_address(std::string_view address) {
	const std::string normalized = normalize_address(address);
	return normalized == "::1" || is_ipv4_loopback(normalized);
}

//Url::host は小文字で、IPv6 の [] は外れている
std::string without_trailing_dot(std::string host) {
	if (portus::ends_with(host, ".")) host.pop_back();
	return host;
}

bool is_loopback_name(std::string_view host) {
	return host == "localhost" || host == "::1" || is_ipv4_loopback(host);
}

bool has_address(const MachineNames& machine, std::string_view address) {
	const std::string normalized = normalize_address(address);
	return std::any_of(machine.addresses.begin(), machine.addresses.end(), [&](const std::string& own) { return normalize_address(own) == normalized; });
}

bool is_own_name(const std::string& host, const MachineNames& machine) {
	if (is_loopback_name(host) || has_address(machine, host)) return true;
	if (std::find(std::begin(kBrowserHosts), std::end(kBrowserHosts), host) != std::end(kBrowserHosts)) return true;
	return !machine.hostname.empty() && (host == machine.hostname || host == machine.hostname.substr(0, machine.hostname.find('.')));
}

std::optional<portus::Url> request_url(const RequestOrigin& request) {
	portus::Url url;
	if (request.host.empty() || !portus::parse_url("http://" + request.host + "/", url)) return std::nullopt;
	return url;
}

//Origin が無ければ (画面を直接開いた・コマンドから) 通す。あれば、開いている名前と同じ出所だけ
bool is_same_origin(const RequestOrigin& request, const portus::Url& url, bool trust_forwarded_proto) {
	if (!request.origin || request.origin->empty()) return true;
	std::string expected = url.origin();
	if (trust_forwarded_proto && request.forwarded_proto) {
		const std::string first = request.forwarded_proto->substr(0, request.forwarded_proto->find(','));
		const std::string proto = portus::to_lower(portus::trim(first));
		if (proto == "http" || proto == "https") expected = proto + "://" + url.host_header();
	}
	portus::Url origin;
	return portus::parse_url(*request.origin, origin) && origin.origin() == expected;
}

}

RequestOrigin request_origin(const portus::RequestContext& ctx) {
	return { ctx.remote_addr, ctx.headers.get("host"), ctx.headers.combined("origin"), ctx.headers.combined("x-forwarded-proto") };
}

bool is_same_machine(const RequestOrigin& request, const MachineNames& machine) {
	if (!is_loopback_address(request.remote_address) && !has_address(machine, request.remote_address)) return false;
	const std::optional<portus::Url> url = request_url(request);
	return url && is_own_name(without_trailing_dot(url->host), machine) && is_same_origin(request, *url, true);
}

bool is_same_machine(const portus::RequestContext& ctx) {
	return is_same_machine(request_origin(ctx), current_machine_names());
}

bool is_direct_loopback(const RequestOrigin& request) {
	if (!is_loopback_address(request.remote_address)) return false;
	const std::optional<portus::Url> url = request_url(request);
	return url && is_loopback_name(without_trailing_dot(url->host)) && is_same_origin(request, *url, false);
}

}
