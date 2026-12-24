// Domain: plugin-framework
#include "wide_text.hpp"

#include <climits>
#include <cstddef>
#include <stdexcept>

#include <windows.h>

namespace memoria::desktop {

namespace {

int checked(std::size_t size) {
	if (size > static_cast<std::size_t>(INT_MAX)) throw std::length_error("text is too long to convert");
	return static_cast<int>(size);
}

}

std::wstring wide(std::string_view text) {
	if (text.empty()) return {};
	const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), checked(text.size()), nullptr, 0);
	std::wstring out(static_cast<std::size_t>(length), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), length);
	return out;
}

std::string narrow(std::wstring_view text) {
	if (text.empty()) return {};
	const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), checked(text.size()), nullptr, 0, nullptr, nullptr);
	std::string out(static_cast<std::size_t>(length), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), length, nullptr, nullptr);
	return out;
}

}
