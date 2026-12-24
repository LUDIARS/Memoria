// Domain: activity-tracking
//最前面のアプリを、動いている OS から読む部分。ここだけが OS ごとに違う
#include "activity/foreground_app.hpp"

#include <string_view>
#include <utility>

#ifdef _WIN32
#include <windows.h>
//windows.h の後に置く
#include <tlhelp32.h>

#include <cstddef>
#include <cstring>
#else
#include <chrono>

#include <lapilli/process.hpp>
#endif

namespace memoria::server::activity {

namespace {

#ifdef _WIN32

std::string to_utf8(std::wstring_view text) {
	if (text.empty()) return "";
	const int length = static_cast<int>(text.size());
	const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), length, nullptr, 0, nullptr, nullptr);
	if (size <= 0) return "";
	std::string out(static_cast<std::size_t>(size), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.data(), length, out.data(), size, nullptr, nullptr);
	return out;
}

std::optional<std::string> window_title(HWND window) {
	const int length = GetWindowTextLengthW(window);
	if (length <= 0) return std::nullopt;
	std::wstring title(static_cast<std::size_t>(length) + 1, L'\0');
	const int copied = GetWindowTextW(window, title.data(), static_cast<int>(title.size()));
	if (copied <= 0) return std::nullopt;
	return to_utf8(std::wstring_view(title).substr(0, static_cast<std::size_t>(copied)));
}

//PowerShell の Get-Process と同じ、.exe の付かない名前。
//プロセスを開かずに一覧から引くので、管理者で動いているアプリの名前も分かる
std::string process_name(DWORD process_id) {
	const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	if (snapshot == INVALID_HANDLE_VALUE) return "unknown";
	std::string name = "unknown";
	PROCESSENTRY32W entry{};
	entry.dwSize = static_cast<DWORD>(sizeof entry);
	for (BOOL has_entry = Process32FirstW(snapshot, &entry); has_entry; has_entry = Process32NextW(snapshot, &entry)) {
		if (entry.th32ProcessID != process_id) continue;
		name = to_utf8(entry.szExeFile);
		break;
	}
	CloseHandle(snapshot);
	constexpr std::size_t kExtensionLength = 4;		//".exe"
	if (name.size() > kExtensionLength && _stricmp(name.c_str() + name.size() - kExtensionLength, ".exe") == 0) name.resize(name.size() - kExtensionLength);
	return name;
}

std::optional<ForegroundApp> read_foreground() {
	const HWND window = GetForegroundWindow();
	if (window == nullptr) return std::nullopt;
	DWORD process_id = 0;
	GetWindowThreadProcessId(window, &process_id);
	return ForegroundApp{ process_name(process_id), window_title(window) };
}

#else

constexpr std::chrono::seconds kCommandTimeout{ 10 };
constexpr std::size_t kMaxOutputBytes = 1024 * 1024;

RunCommand command_runner(runtime::StopFlag stop) {
	return [stop = std::move(stop)](const std::vector<std::string>& argv) -> std::optional<std::string> {
		lapilli::process::Spec spec;
		spec.argv = argv;
		spec.timeout = kCommandTimeout;
		spec.max_stdout = kMaxOutputBytes;
		spec.stderr_tail_only = true;
		lapilli::process::Result result = lapilli::process::run(spec, stop.get());
		if (result.cancelled) throw runtime::Stopped{};
		return result.ok() ? std::optional(std::move(result.out)) : std::nullopt;
	};
}

#endif

}

ForegroundReader system_foreground_reader([[maybe_unused]] runtime::StopFlag stop) {
#if defined(_WIN32)
	return read_foreground;
#elif defined(__APPLE__)
	return [run = command_runner(std::move(stop))] { return foreground_from_osascript(run); };
#else
	return [run = command_runner(std::move(stop))] { return foreground_from_xdotool(run); };
#endif
}

}
