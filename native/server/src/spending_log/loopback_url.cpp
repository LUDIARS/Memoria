// Domain: spending-log
#include "spending_log/loopback_url.hpp"

#include <optional>
#include <stdexcept>

namespace memoria::server::spending_log {

namespace {

//読んだ後のホスト名なので、IPv4 はいつも 4 つの数 (127.1 や 0x7f000001 も 127.0.0.1 になっている)
bool is_loopback(const std::string& host) {
	if (host == "localhost" || host == "::1") return true;
	const bool is_ipv4 = host.find_first_not_of("0123456789.") == std::string::npos;
	return is_ipv4 && host.starts_with("127.");
}

}

net::WebUrl parse_loopback_url(const std::string& written, const LoopbackRefusals& refusals) {
	const std::optional<net::WebUrl> url = net::parse_web_url(written);
	if (!url) throw std::runtime_error(refusals.not_a_url);
	if (!net::is_http(*url)) throw std::runtime_error(refusals.not_http);
	if (!is_loopback(url->bare_hostname())) throw std::runtime_error(refusals.not_loopback);
	return *url;
}

}
