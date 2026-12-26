// Domain: service-runtime
#include "config.hpp"

#include <cmath>
#include <stdexcept>

#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>

#include "net/ip_address.hpp"

namespace memoria::server {

ServerConfig load_server_config(const EnvLookup& env, const std::filesystem::path& working_dir) {
	ServerConfig config;
	config.server_dir = working_dir;
	if (const auto text = env("MEMORIA_PORT")) {
		const std::optional<double> port = portus::js_number(*text);
		if (!port || *port < 0 || *port > 65535 || std::floor(*port) != *port) throw std::invalid_argument("MEMORIA_PORT is not a port number: " + *text);
		config.port = static_cast<int>(*port);
	}
	if (const auto address = env("MEMORIA_LISTEN_ADDRESS")) {
		//空も断る: 狭めるつもりの書き落としで、すべてのアドレスに開かない
		if (!net::parse_ip_address(*address)) throw std::invalid_argument("MEMORIA_LISTEN_ADDRESS is not an IP address (like 127.0.0.1 or ::1): \"" + *address + "\"");
		config.listen_address = *address;
	}
	const auto data = env("MEMORIA_DATA");
	const std::filesystem::path data_dir = data ? shared::path_from_utf8(*data) : std::filesystem::path("..") / "data";
	config.data_dir = (working_dir / data_dir).lexically_normal();
	return config;
}

}
