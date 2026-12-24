// Domain: plugin-framework
#include "server_process.hpp"

#include <array>
#include <cstddef>
#include <cstdlib>

#include "quit_console.hpp"
#include "wide_text.hpp"
#include "windows_error.hpp"

namespace memoria::desktop {

namespace {

constexpr DWORD kAfterKillMs = 2000;

UniqueHandle job_that_dies_with_us() {
	UniqueHandle job(CreateJobObjectW(nullptr, nullptr));
	if (!job) throw WindowsError("本体をまとめる入れ物を作れません", GetLastError());
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	if (!SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof limits)) throw WindowsError("本体をまとめる入れ物を作れません", GetLastError());
	return job;
}

//子に渡す標準入出力。端末や CI から起こしたときは、そこへ出す。窓だけで動いているときは捨てる
UniqueHandle inheritable_output(DWORD which) {
	const HANDLE ours = GetStdHandle(which);
	HANDLE copy = nullptr;
	if (ours != nullptr && ours != INVALID_HANDLE_VALUE && DuplicateHandle(GetCurrentProcess(), ours, GetCurrentProcess(), &copy, 0, TRUE, DUPLICATE_SAME_ACCESS)) return UniqueHandle(copy);
	SECURITY_ATTRIBUTES inherit{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
	return UniqueHandle(CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr));
}

UniqueHandle inheritable_nothing() {
	SECURITY_ATTRIBUTES inherit{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
	return UniqueHandle(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr));
}

//渡す口を、標準入出力の 3 つだけに絞る
class InheritedOnly {
public:
	explicit InheritedOnly(std::array<HANDLE, 3>& handles) {
		SIZE_T size = 0;
		InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
		storage_.resize(size);
		if (!InitializeProcThreadAttributeList(list(), 1, 0, &size)) throw WindowsError("本体を起こす用意ができません", GetLastError());
		if (!UpdateProcThreadAttribute(list(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles.data(), sizeof(HANDLE) * handles.size(), nullptr, nullptr)) {
			const DWORD code = GetLastError();
			DeleteProcThreadAttributeList(list());
			throw WindowsError("本体を起こす用意ができません", code);
		}
	}
	~InheritedOnly() { DeleteProcThreadAttributeList(list()); }
	InheritedOnly(const InheritedOnly&) = delete;
	InheritedOnly& operator=(const InheritedOnly&) = delete;

	// NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): 中身が非公開の構造体なので、Win32 が答えた大きさのバイト列に置く (§C2.5)
	[[nodiscard]] LPPROC_THREAD_ATTRIBUTE_LIST list() { return reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage_.data()); }

private:
	std::vector<unsigned char> storage_;
};

}

ServerProcess::ServerProcess(const ServerLayout& layout, const std::vector<std::pair<std::string, std::string>>& added) : job_(job_that_dies_with_us()) {
	for (const auto& [name, value] : added) _wputenv_s(wide(name).c_str(), wide(value).c_str());		//自分の環境に入れると、子にもそのまま渡る

	const UniqueHandle input = inheritable_nothing();
	const UniqueHandle output = inheritable_output(STD_OUTPUT_HANDLE);
	const UniqueHandle error = inheritable_output(STD_ERROR_HANDLE);
	if (!input || !output || !error) throw WindowsError("本体の出力先を用意できません", GetLastError());
	std::array<HANDLE, 3> handles{ input.get(), output.get(), error.get() };
	InheritedOnly inherited(handles);
	STARTUPINFOEXW startup{};
	startup.StartupInfo.cb = sizeof startup;
	startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
	startup.StartupInfo.hStdInput = input.get();
	startup.StartupInfo.hStdOutput = output.get();
	startup.StartupInfo.hStdError = error.get();
	startup.lpAttributeList = inherited.list();

	const std::wstring program = layout.program.wstring();
	std::wstring command = L"\"" + program + L"\"";
	//新しいグループにするのは、終わる合図 (Ctrl+Break) を本体の側だけに送るため
	constexpr DWORD kFlags = CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP | EXTENDED_STARTUPINFO_PRESENT;
	PROCESS_INFORMATION info{};
	if (!CreateProcessW(program.c_str(), command.data(), nullptr, nullptr, TRUE, kFlags, nullptr, layout.working_dir.c_str(), &startup.StartupInfo, &info)) {
		throw WindowsError("本体を起こせません", GetLastError());
	}
	process_ = UniqueHandle(info.hProcess);
	const UniqueHandle thread(info.hThread);
	id_ = info.dwProcessId;
	if (!AssignProcessToJobObject(job_.get(), process_.get())) {
		const DWORD code = GetLastError();
		TerminateProcess(process_.get(), 1);
		throw WindowsError("本体をまとめられません", code);
	}
	ResumeThread(thread.get());
}

bool ServerProcess::is_running() const {
	return WaitForSingleObject(process_.get(), 0) == WAIT_TIMEOUT;
}

std::optional<DWORD> ServerProcess::exit_code() const {
	DWORD code = 0;
	if (is_running() || !GetExitCodeProcess(process_.get(), &code)) return std::nullopt;
	return code;
}

bool ServerProcess::stop(std::chrono::milliseconds patience) {
	if (is_running() && send_ctrl_break(id_)) WaitForSingleObject(process_.get(), static_cast<DWORD>(patience.count()));
	const bool has_ended = !is_running();
	TerminateJobObject(job_.get(), 1);		//本体が先に終わっても、本体が起こしたものは残っていることがある
	WaitForSingleObject(process_.get(), kAfterKillMs);
	return has_ended;
}

}
