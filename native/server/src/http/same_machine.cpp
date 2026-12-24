// Domain: http-api
#include "http/same_machine.hpp"

#include <algorithm>
#include <iterator>
#include <string_view>

#include <portus/url.hpp>
#include <portus/util.hpp>

#include "js/ascii_integer.hpp"

namespace memoria::server::http {

namespace {

//中継 (Cloudflare Access など) の向こうで名前ごとに入口の決まりを持つ、公開用の名前 (server/browser-host-config.ts)
constexpr std::string_view kBrowserHosts[] = { "memoria.ai-run-do.com" };

//Tailscale が端末に配るアドレス: 100.64.0.0/10 と fd7a:115c:a1e0::/48
constexpr int kTailscaleFirst = 100;
constexpr int kTailscaleSecondLow = 64;
constexpr int kTailscaleSecondHigh = 127;
constexpr std::string_view kTailscaleIpv6 = "fd7a:115c:a1e0:";
constexpr std::string_view kTailscaleNames = ".ts.net";

constexpr std::string_view kExtensionSchemes[] = { "chrome-extension://", "moz-extension://" };

constexpr std::string_view kMappedPrefix = "::ffff:";

//"a.b.c.d" の 4 つの数。形が違えば空
std::vector<std::string> ipv4_parts(std::string_view address) {
	std::vector<std::string> parts = portus::split(address, '.');
	const bool is_ipv4 = parts.size() == 4 && std::all_of(parts.begin(), parts.end(), [](const std::string& part) {
		return !part.empty() && part.size() <= 3 && std::all_of(part.begin(), part.end(), [](char c) { return c >= '0' && c <= '9'; });
	});
	return is_ipv4 ? parts : std::vector<std::string>();
}

bool is_ipv4_loopback(std::string_view address) {
	const std::vector<std::string> parts = ipv4_parts(address);
	return !parts.empty() && parts[0] == "127";
}

bool is_tailscale_address(std::string_view normalized) {
	if (portus::starts_with(normalized, kTailscaleIpv6)) return true;
	const std::vector<std::string> parts = ipv4_parts(normalized);
	if (parts.empty() || js::parse_ascii_integer<int>(parts[0]) != kTailscaleFirst) return false;
	const int second = js::parse_ascii_integer<int>(parts[1]).value_or(0);		//ipv4_parts が 3 桁までの数と確かめている
	return second >= kTailscaleSecondLow && second <= kTailscaleSecondHigh;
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

//この端末も Tailscale に入っているときだけ、その範囲のアドレスを仲間とみなす (同じ範囲は、回線の業者も使うことがある)
bool is_tailscale_peer(const MachineNames& machine, std::string_view address) {
	return is_tailscale_address(normalize_address(address))
		&& std::any_of(machine.addresses.begin(), machine.addresses.end(), [](const std::string& own) { return is_tailscale_address(normalize_address(own)); });
}

//端末の名前は Tailscale の画面で変えられるので、名前の部分は問わない。*.ts.net は Tailscale だけが割り振り、よその人がこの端末へ向けられない
bool is_tailscale_name(const std::string& host) {
	return host.size() > kTailscaleNames.size() && portus::ends_with(host, kTailscaleNames);
}

bool is_extension(const std::optional<std::string>& origin) {
	return origin && std::any_of(std::begin(kExtensionSchemes), std::end(kExtensionSchemes), [&](std::string_view scheme) { return portus::starts_with(*origin, scheme); });
}

//よそのページが起こした要求。Origin の付かない読み込み (画像や script として読むもの) も、ブラウザがこの印を付ける。
//リンクから画面を開くのは通す
bool is_started_by_other_page(const RequestOrigin& request) {
	return (request.fetch_site == "cross-site" || request.fetch_site == "same-site") && request.fetch_mode != "navigate";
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

RequestOrigin request_origin(const portus::Headers& headers, std::string_view remote_address) {
	return {
		std::string(remote_address), headers.get("host"), headers.combined("origin"), headers.combined("x-forwarded-proto"),
		portus::to_lower(headers.get("sec-fetch-site")), portus::to_lower(headers.get("sec-fetch-mode")),
	};
}

RequestOrigin request_origin(const portus::RequestContext& ctx) {
	return request_origin(ctx.headers, ctx.remote_addr);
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

std::optional<std::string> extension_origin(const RequestOrigin& request) {
	if (!is_extension(request.origin)) return std::nullopt;
	RequestOrigin direct = request;
	direct.origin.reset();
	return is_direct_loopback(direct) ? request.origin : std::nullopt;
}

bool is_known_address(std::string_view remote_address, const MachineNames& machine) {
	return is_loopback_address(remote_address) || has_address(machine, remote_address) || is_tailscale_peer(machine, remote_address);
}

bool is_known_source(const RequestOrigin& request, const MachineNames& machine) {
	if (extension_origin(request)) return true;
	if (is_started_by_other_page(request)) return false;
	if (!is_known_address(request.remote_address, machine)) return false;
	const std::optional<portus::Url> url = request_url(request);
	if (!url) return false;
	const std::string host = without_trailing_dot(url->host);
	return (is_own_name(host, machine) || is_tailscale_name(host)) && is_same_origin(request, *url, true);
}

}
