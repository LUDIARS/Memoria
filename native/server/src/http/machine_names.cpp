#include "http/machine_names.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <cstddef>
#include <cstring>
#include <optional>

#include <portus/util.hpp>

namespace memoria::server::http {

namespace {

constexpr std::size_t kHostnameBytes = 256;

std::optional<std::string> address_text(const sockaddr* address) {
	if (!address) return std::nullopt;
	char text[INET6_ADDRSTRLEN] = {};
	//sockaddr を実際の型へ写して読む (別の型のポインタとして読まない)
	if (address->sa_family == AF_INET) {
		sockaddr_in v4{};
		std::memcpy(&v4, address, sizeof v4);
		if (!inet_ntop(AF_INET, &v4.sin_addr, text, sizeof text)) return std::nullopt;
	} else if (address->sa_family == AF_INET6) {
		sockaddr_in6 v6{};
		std::memcpy(&v6, address, sizeof v6);
		if (!inet_ntop(AF_INET6, &v6.sin6_addr, text, sizeof text)) return std::nullopt;
	} else {
		return std::nullopt;
	}
	return std::string(text);
}

std::vector<std::string> interface_addresses() {
	std::vector<std::string> out;
#ifdef _WIN32
	constexpr int kAttempts = 4;	//調べている間にインターフェースが増えると、必要な大きさが変わる
	ULONG size = 16 * 1024;
	std::vector<unsigned char> buffer;
	ULONG result = ERROR_BUFFER_OVERFLOW;
	for (int attempt = 0; attempt < kAttempts && result == ERROR_BUFFER_OVERFLOW; ++attempt) {
		buffer.resize(size);
		result = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
			nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()), &size);
	}
	if (result != NO_ERROR) return out;
	for (const auto* adapter = reinterpret_cast<const IP_ADAPTER_ADDRESSES*>(buffer.data()); adapter; adapter = adapter->Next) {
		if (adapter->OperStatus != IfOperStatusUp) continue;
		for (const auto* unicast = adapter->FirstUnicastAddress; unicast; unicast = unicast->Next) {
			if (auto text = address_text(unicast->Address.lpSockaddr)) out.push_back(std::move(*text));
		}
	}
#else
	ifaddrs* list = nullptr;
	if (getifaddrs(&list) != 0) return out;
	for (const ifaddrs* entry = list; entry; entry = entry->ifa_next) {
		if (!(entry->ifa_flags & IFF_UP) || !(entry->ifa_flags & IFF_RUNNING)) continue;
		if (auto text = address_text(entry->ifa_addr)) out.push_back(std::move(*text));
	}
	freeifaddrs(list);
#endif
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
