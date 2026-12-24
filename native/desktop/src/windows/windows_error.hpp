// Domain: plugin-framework
#pragma once
#include <stdexcept>
#include <string>

#include <windows.h>

namespace memoria::desktop {

//Windows の失敗。文は "<何をしようとしたか>: <Windows の説明> (番号)"
class WindowsError : public std::runtime_error {
public:
	WindowsError(const std::string& what, DWORD code);
	[[nodiscard]] DWORD code() const { return code_; }

private:
	DWORD code_;
};

[[nodiscard]] std::string describe_windows_code(DWORD code);

//例外を外へ出せない所 (窓の手続き・COM の呼び戻し) の失敗を、標準エラーとデバッガに残す
void report_failure(const char* where, const char* reason) noexcept;

}
