// Domain: plugin-framework
#include "login_command.hpp"

#include <algorithm>

namespace memoria::desktop {

namespace {

//Windows のパスは大文字と小文字を区別しない。登録も比べる相手も自分が書いた同じ文字列なので、ASCII だけ見れば足りる
wchar_t lowered(wchar_t c) {
	return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c - L'A' + L'a') : c;
}

std::wstring quoted(const std::filesystem::path& program) {
	return L"\"" + program.wstring() + L"\"";
}

}

std::wstring login_command(const std::filesystem::path& program) {
	return quoted(program) + L" --hidden";
}

bool starts_this_program(std::wstring_view command, const std::filesystem::path& program) {
	const std::wstring wanted = quoted(program);
	if (command.size() < wanted.size()) return false;
	return std::ranges::equal(command.substr(0, wanted.size()), wanted, {}, lowered, lowered);
}

}
