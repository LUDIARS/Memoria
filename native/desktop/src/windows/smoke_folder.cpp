// Domain: plugin-framework
#include "smoke_folder.hpp"

#include <stdexcept>
#include <string>
#include <system_error>

//windows.h より先に置く
#include <winsock2.h>

#include <windows.h>

namespace memoria::desktop {

namespace {

constexpr int kRemoveTries = 20;
constexpr DWORD kRemoveEveryMs = 250;

class Winsock {
public:
	Winsock() {
		WSADATA unused{};
		if (WSAStartup(MAKEWORD(2, 2), &unused) != 0) throw std::runtime_error("winsock does not start");
	}
	~Winsock() { WSACleanup(); }
	Winsock(const Winsock&) = delete;
	Winsock& operator=(const Winsock&) = delete;
};

}

SmokeFolder::SmokeFolder() : path_(std::filesystem::temp_directory_path() / ("memoria-desktop-smoke-" + std::to_string(GetCurrentProcessId()))) {
	std::filesystem::create_directories(path_ / "server");
	std::filesystem::create_directories(path_ / "data");
}

SmokeFolder::~SmokeFolder() {
	std::error_code error;
	for (int left = kRemoveTries; left > 0; --left) {		//WebView2 のプロセスは少し遅れて終わり、それまでファイルを握っている
		std::filesystem::remove_all(path_, error);
		if (!error) return;
		Sleep(kRemoveEveryMs);
	}
}

int free_port() {
	const Winsock started;
	const SOCKET probe = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (probe == INVALID_SOCKET) throw std::runtime_error("cannot open a socket");
	sockaddr_in address{};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	int size = sizeof address;
	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): ソケット API は sockaddr* で受け取る (§C2.5)
	const bool is_found = bind(probe, reinterpret_cast<const sockaddr*>(&address), size) == 0 && getsockname(probe, reinterpret_cast<sockaddr*>(&address), &size) == 0;
	closesocket(probe);
	if (!is_found) throw std::runtime_error("no free port");
	return ntohs(address.sin_port);
}

}
