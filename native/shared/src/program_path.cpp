// Domain: native-foundation
#include "memoria/shared/program_path.hpp"

#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <cstdint>
#include <mach-o/dyld.h>
#endif

namespace memoria::shared {

#ifdef _WIN32

std::filesystem::path program_path() {
	std::wstring path(32'768, L'\0');		//Windows のパスの上限
	const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
	if (size == 0 || size == path.size()) throw std::runtime_error("cannot find the path of this program");
	path.resize(size);
	return path;
}

#elif defined(__APPLE__)

std::filesystem::path program_path() {
	std::uint32_t size = 0;
	_NSGetExecutablePath(nullptr, &size);
	std::string path(size, '\0');
	if (_NSGetExecutablePath(path.data(), &size) != 0) throw std::runtime_error("cannot find the path of this program");
	return std::filesystem::canonical(path.c_str());
}

#else

std::filesystem::path program_path() {
	return std::filesystem::read_symlink("/proc/self/exe");
}

#endif

}
