// Domain: plugin-framework
#include "windows_error.hpp"

#include <array>
#include <cstdio>

#include "wide_text.hpp"

namespace memoria::desktop {

WindowsError::WindowsError(const std::string& what, DWORD code) : std::runtime_error(what + ": " + describe_windows_code(code)), code_(code) {}

std::string describe_windows_code(DWORD code) {
	std::array<wchar_t, 512> text{};
	constexpr DWORD kFlags = FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK;
	const DWORD length = FormatMessageW(kFlags, nullptr, code, 0, text.data(), static_cast<DWORD>(text.size()), nullptr);
	std::array<char, 16> number{};
	std::snprintf(number.data(), number.size(), "0x%08lX", static_cast<unsigned long>(code));
	std::string description = narrow({ text.data(), length });
	while (!description.empty() && description.back() == ' ') description.pop_back();
	return description.empty() ? number.data() : description + " (" + number.data() + ")";
}

void report_failure(const char* where, const char* reason) noexcept {
	std::fprintf(stderr, "[memoria-desktop] %s: %s\n", where, reason);
	OutputDebugStringA(where);
	OutputDebugStringA(reason);
}

}
