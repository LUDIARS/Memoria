// Domain: http-api
#include "health/resident_memory.hpp"

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <fstream>
#include <unistd.h>
#endif

namespace memoria::server::health {

std::optional<std::uint64_t> resident_memory_bytes() {
#ifdef _WIN32
	PROCESS_MEMORY_COUNTERS counters{};
	counters.cb = sizeof counters;
	if (!GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters)) return std::nullopt;
	return counters.WorkingSetSize;
#else
	//statm の 2 つ目が、載っているページの数
	std::ifstream in("/proc/self/statm");
	std::uint64_t total_pages = 0;
	std::uint64_t resident_pages = 0;
	if (!(in >> total_pages >> resident_pages)) return std::nullopt;
	const long page = sysconf(_SC_PAGESIZE);
	if (page <= 0) return std::nullopt;
	return resident_pages * static_cast<std::uint64_t>(page);
#endif
}

}
