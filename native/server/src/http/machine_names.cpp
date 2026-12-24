// Domain: http-api
#include "http/machine_names.hpp"

#ifdef _WIN32
#include <winsock2.h>
#else
#include <unistd.h>
#endif

#include <cstddef>
#include <utility>

#include <portus/util.hpp>

#include "net/interfaces.hpp"

namespace memoria::server::http {

namespace {

constexpr std::size_t kHostnameBytes = 256;

std::vector<std::string> interface_addresses() {
	std::vector<std::string> out;
	for (net::Interface& found : net::active_interfaces()) {
		for (std::string& address : found.addresses) out.push_back(std::move(address));
	}
	return out;
}

std::string machine_hostname() {
	char name[kHostnameBytes] = {};
	if (gethostname(name, static_cast<int>(sizeof name - 1)) != 0) return "";
	std::string out = portus::to_lower(name);
	if (portus::ends_with(out, ".")) out.pop_back();
	return out;
}

}

MachineNames current_machine_names() {
	return { machine_hostname(), interface_addresses() };
}

}
