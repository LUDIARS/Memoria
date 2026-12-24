// Domain: plugin-framework
#include "hooks/computer.hpp"

#include <array>
#include <filesystem>

#include <memoria/shared/path_text.hpp>
#include <portus/socket.hpp>

#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <lmcons.h>
#else
#include <pwd.h>
#include <unistd.h>
#endif

namespace memoria::mcp::hooks {

namespace {

constexpr std::size_t kMaxHostBytes = 256;

}

std::string host_name() {
	portus::net_init();
	std::array<char, kMaxHostBytes> name{};
	return gethostname(name.data(), static_cast<int>(name.size() - 1)) == 0 ? std::string(name.data()) : "";
}

#ifdef _WIN32

std::string user_name() {
	std::array<wchar_t, UNLEN + 1> name{};
	DWORD size = static_cast<DWORD>(name.size());
	return GetUserNameW(name.data(), &size) ? shared::utf8_from_path(std::filesystem::path(name.data())) : "";
}

#else

std::string user_name() {
	std::array<char, 16'384> buffer{};
	passwd entry{};
	passwd* found = nullptr;
	return getpwuid_r(getuid(), &entry, buffer.data(), buffer.size(), &found) == 0 && found ? found->pw_name : "";
}

#endif

}
