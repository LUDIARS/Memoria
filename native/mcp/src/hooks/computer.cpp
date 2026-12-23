#include "hooks/computer.hpp"

#include <array>
#include <stdexcept>

#include <memoria/shared/path_text.hpp>
#include <portus/socket.hpp>

#ifdef _WIN32
#include <windows.h>
#include <lmcons.h>
#else
#include <pwd.h>
#include <unistd.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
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

std::filesystem::path own_executable() {
	std::wstring path(32'768, L'\0');		//Windows のパスの上限
	const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
	if (size == 0 || size == path.size()) throw std::runtime_error("cannot find the path of this program");
	path.resize(size);
	return path;
}

#else

std::string user_name() {
	std::array<char, 16'384> buffer{};
	passwd entry{};
	passwd* found = nullptr;
	return getpwuid_r(getuid(), &entry, buffer.data(), buffer.size(), &found) == 0 && found ? found->pw_name : "";
}

std::filesystem::path own_executable() {
#ifdef __APPLE__
	std::uint32_t size = 0;
	_NSGetExecutablePath(nullptr, &size);
	std::string path(size, '\0');
	if (_NSGetExecutablePath(path.data(), &size) != 0) throw std::runtime_error("cannot find the path of this program");
	return std::filesystem::canonical(path.c_str());
#else
	return std::filesystem::read_symlink("/proc/self/exe");
#endif
}

#endif

}
