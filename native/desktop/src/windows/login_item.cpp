// Domain: plugin-framework
#include "login_item.hpp"

#include <array>
#include <cstddef>
#include <string>

#include <windows.h>

#include "login_command.hpp"
#include "windows_error.hpp"

namespace memoria::desktop {

namespace {

constexpr const wchar_t* kRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
//タスク マネージャーの「スタートアップ アプリ」で切ったかどうか。先頭のバイトが奇数なら切ってある
constexpr const wchar_t* kApprovedKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
constexpr const wchar_t* kValueName = L"MemoriaDesktop";
constexpr std::size_t kMaxCommandLetters = 4096;

std::wstring registered_command() {
	std::wstring command(kMaxCommandLetters, L'\0');
	DWORD bytes = static_cast<DWORD>(command.size() * sizeof(wchar_t));
	if (RegGetValueW(HKEY_CURRENT_USER, kRunKey, kValueName, RRF_RT_REG_SZ, nullptr, command.data(), &bytes) != ERROR_SUCCESS) return {};
	command.resize(bytes / sizeof(wchar_t));
	while (!command.empty() && command.back() == L'\0') command.pop_back();
	return command;
}

bool is_switched_off() {
	std::array<BYTE, 64> state{};
	DWORD bytes = static_cast<DWORD>(state.size());
	if (RegGetValueW(HKEY_CURRENT_USER, kApprovedKey, kValueName, RRF_RT_REG_BINARY, nullptr, state.data(), &bytes) != ERROR_SUCCESS) return false;
	return bytes > 0 && state[0] % 2 == 1;
}

void remove_value(const wchar_t* key) {
	const LSTATUS result = RegDeleteKeyValueW(HKEY_CURRENT_USER, key, kValueName);
	if (result != ERROR_SUCCESS && result != ERROR_FILE_NOT_FOUND) throw WindowsError("自動起動の設定を消せません", static_cast<DWORD>(result));
}

}

bool starts_at_login(const std::filesystem::path& program) {
	return starts_this_program(registered_command(), program) && !is_switched_off();
}

void set_starts_at_login(const std::filesystem::path& program, bool enabled) {
	if (!enabled) {
		remove_value(kRunKey);
		return;
	}
	const std::wstring command = login_command(program);
	const DWORD bytes = static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t));
	const LSTATUS result = RegSetKeyValueW(HKEY_CURRENT_USER, kRunKey, kValueName, REG_SZ, command.c_str(), bytes);
	if (result != ERROR_SUCCESS) throw WindowsError("自動起動を登録できません", static_cast<DWORD>(result));
	remove_value(kApprovedKey);
}

}
