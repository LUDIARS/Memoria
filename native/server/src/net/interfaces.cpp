// Domain: public-web-access
#include "net/interfaces.hpp"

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
#endif

#include <algorithm>
#include <cstring>
#include <memory>
#include <optional>
#include <utility>

#ifdef _WIN32
#include <filesystem>

#include <memoria/shared/path_text.hpp>
#endif

namespace memoria::server::net {

namespace {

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

}

#ifdef _WIN32

std::vector<Interface> active_interfaces() {
	std::vector<Interface> out;
	constexpr int kAttempts = 4;	//調べている間にインターフェースが増えると、必要な大きさが変わる
	ULONG size = 16 * 1024;
	std::vector<unsigned char> buffer;
	ULONG result = ERROR_BUFFER_OVERFLOW;
	for (int attempt = 0; attempt < kAttempts && result == ERROR_BUFFER_OVERFLOW; ++attempt) {
		buffer.resize(size);
		result = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
			// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): GetAdaptersAddresses はバイトの領域に構造体を並べて書く (§C2.5)
			nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data()), &size);
	}
	if (result != NO_ERROR) return out;
	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): GetAdaptersAddresses はバイトの領域に構造体を並べて書く (§C2.5)
	for (const auto* adapter = reinterpret_cast<const IP_ADAPTER_ADDRESSES*>(buffer.data()); adapter; adapter = adapter->Next) {
		if (adapter->OperStatus != IfOperStatusUp) continue;
		Interface found;
		if (adapter->FriendlyName) found.name = shared::utf8_from_path(std::filesystem::path(adapter->FriendlyName));
		found.is_loopback = adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK;
		for (const auto* unicast = adapter->FirstUnicastAddress; unicast; unicast = unicast->Next) {
			if (auto text = address_text(unicast->Address.lpSockaddr)) found.addresses.push_back(std::move(*text));
		}
		out.push_back(std::move(found));
	}
	return out;
}

#else

std::vector<Interface> active_interfaces() {
	std::vector<Interface> out;
	ifaddrs* list = nullptr;
	if (getifaddrs(&list) != 0) return out;
	const std::unique_ptr<ifaddrs, decltype(&freeifaddrs)> owned(list, freeifaddrs);
	for (const ifaddrs* entry = list; entry; entry = entry->ifa_next) {
		if (!(entry->ifa_flags & IFF_UP) || !(entry->ifa_flags & IFF_RUNNING)) continue;
		std::optional<std::string> text = address_text(entry->ifa_addr);
		if (!text) continue;
		//1 つのアドレスごとに 1 行で返るので、同じ名前をまとめる
		auto found = std::ranges::find(out, entry->ifa_name, &Interface::name);
		if (found == out.end()) found = out.insert(out.end(), { entry->ifa_name, (entry->ifa_flags & IFF_LOOPBACK) != 0, {} });
		found->addresses.push_back(std::move(*text));
	}
	return out;
}

#endif

}
