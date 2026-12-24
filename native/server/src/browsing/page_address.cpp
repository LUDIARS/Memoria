// Domain: browsing-history
#include "browsing/page_address.hpp"

#include <algorithm>
#include <cstddef>

#include <portus/util.hpp>

#include "net/web_url.hpp"

namespace memoria::server::browsing {

namespace {

struct Address {
	std::string host;
	std::string path;
};

//"chrome://settings/x" のような独自のスキーム。Lapilli の URL は中身を分けないので、ここで分ける
Address split_opaque(std::string_view rest) {
	rest = rest.substr(0, rest.find_first_of("?#"));
	if (!portus::starts_with(rest, "//")) return { "", std::string(rest) };
	rest.remove_prefix(2);
	const std::size_t slash = std::min(rest.find('/'), rest.size());
	std::string_view host = rest.substr(0, slash);
	if (const std::size_t at = host.rfind('@'); at != std::string_view::npos) host.remove_prefix(at + 1);
	const std::size_t port = host.starts_with('[') ? host.find(':', std::min(host.find(']'), host.size())) : host.find(':');
	return { portus::to_lower(host.substr(0, port)), std::string(rest.substr(slash)) };
}

std::optional<Address> address_of(std::string_view url) {
	const std::optional<net::WebUrl> parsed = net::parse_web_url(url);
	if (!parsed) return std::nullopt;
	if (!parsed->special) return split_opaque(parsed->opaque);
	return Address{ parsed->hostname, parsed->pathname };
}

}

std::optional<std::string> host_of(std::string_view url) {
	std::optional<Address> address = address_of(url);
	if (!address) return std::nullopt;
	return std::move(address->host);
}

std::string first_path_segment(std::string_view url) {
	const std::optional<Address> address = address_of(url);
	if (!address) return "";
	const std::size_t start = address->path.find_first_not_of('/');
	if (start == std::string::npos) return "";
	return address->path.substr(start, address->path.find('/', start) - start);
}

bool is_this_machine(std::string_view host) {
	return host == "localhost" || host == "127.0.0.1" || host == "0.0.0.0" || host == "::1" || host == "[::1]";
}

}
