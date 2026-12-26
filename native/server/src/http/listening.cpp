// Domain: service-runtime
#include "http/listening.hpp"

#include <algorithm>
#include <exception>
#include <string_view>

namespace memoria::server::http {

namespace {

constexpr std::string_view kEveryAddress[] = { "", "::", "0.0.0.0" };

}

int listen(portus::HttpServer& http, int port, const std::string& address, const portus::Logger& log) {
	if (!address.empty()) {
		const int bound = http.listen(port, address);
		//Discord の仕事とデスクトップ版は、本体を 127.0.0.1 で呼ぶ
		if (address != "127.0.0.1" && std::ranges::find(kEveryAddress, address) == std::end(kEveryAddress)) {
			log.warn("not reachable at 127.0.0.1 (MEMORIA_LISTEN_ADDRESS is " + address + "); the Discord bot and the desktop app need it");
		}
		return bound;
	}
	try {
		return http.listen(port, "::");
	} catch (const std::exception& error) {
		log.warn(std::string("cannot listen on IPv6, using IPv4 only: ") + error.what());
		return http.listen(port, "0.0.0.0");
	}
}

std::string listening_url(int port, const std::string& address) {
	const bool is_everywhere = std::ranges::find(kEveryAddress, address) != std::end(kEveryAddress);
	const std::string host = is_everywhere ? "localhost" : address.contains(':') ? "[" + address + "]" : address;
	return "http://" + host + ":" + std::to_string(port);
}

}
