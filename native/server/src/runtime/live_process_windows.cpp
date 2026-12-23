#ifdef _WIN32
#include "runtime/live_process.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cwchar>
#include <mutex>
#include <thread>

#include <memoria/shared/path_text.hpp>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace memoria::server::runtime {

namespace {

constexpr DWORD kPollMs = 50;
constexpr DWORD kReadBytes = 64 * 1024;
constexpr DWORD kWriteBytes = 1024 * 1024;
constexpr std::chrono::seconds kDrainAfterKill{ 1 };		//止めたあと、逃げた孫が出力を握っていても、これ以上は待たない
//libuv が Windows で使う番号
constexpr int kNotFoundCode = -4058;
constexpr int kNoAccessCode = -4092;
constexpr int kInvalidCode = -4071;
constexpr int kUnknownCode = -4094;

class Handle {
public:
	Handle() = default;
	Handle(const Handle&) = delete;
	Handle& operator=(const Handle&) = delete;
	~Handle() { close(); }

	void close() {
		if (value != nullptr && value != INVALID_HANDLE_VALUE) CloseHandle(value);
		value = nullptr;
	}

	HANDLE value = nullptr;
};

struct Pipe {
	Pipe() {
		SECURITY_ATTRIBUTES inherit{ sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE };
		if (!CreatePipe(&read.value, &write.value, &inherit, 0)) throw std::runtime_error("cannot make a pipe");
	}

	Handle read;
	Handle write;
};

std::wstring wide(const std::string& text) {
	return shared::path_from_utf8(text).wstring();
}

std::wstring wide_text(const std::string& text) {
	if (text.empty()) return {};
	const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
	std::wstring out(static_cast<std::size_t>(size), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
	return out;
}

LaunchError error_of(DWORD code, const std::string& program) {
	if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND || code == ERROR_DIRECTORY) return { program, "ENOENT", kNotFoundCode };
	if (code == ERROR_ACCESS_DENIED) return { program, "EACCES", kNoAccessCode };
	return { program, "UNKNOWN", kUnknownCode };
}

//名前の順 (大文字と小文字は同じ) に並べた、CreateProcess の環境の形
std::wstring environment_block(const lapilli::process::EnvList& env) {
	std::vector<std::pair<std::wstring, std::wstring>> entries;
	for (const auto& [key, value] : env) entries.emplace_back(wide_text(key), wide_text(value));
	std::ranges::sort(entries, [](const auto& a, const auto& b) {
		return CompareStringOrdinal(a.first.c_str(), -1, b.first.c_str(), -1, TRUE) == CSTR_LESS_THAN;
	});
	std::wstring block;
	for (const auto& [key, value] : entries) {
		block += key + L"=" + value;
		block.push_back(L'\0');
	}
	block.push_back(L'\0');
	if (entries.empty()) block.push_back(L'\0');
	return block;
}

//渡す口を 3 つだけに絞るための並び
class InheritedHandles {
public:
	explicit InheritedHandles(std::vector<HANDLE> handles) : handles_(std::move(handles)) {
		SIZE_T size = 0;
		InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
		storage_.resize(size);
		if (!InitializeProcThreadAttributeList(list(), 1, 0, &size)) throw std::runtime_error("cannot prepare a process");
		if (!UpdateProcThreadAttribute(list(), 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles_.data(), handles_.size() * sizeof(HANDLE), nullptr, nullptr)) {
			DeleteProcThreadAttributeList(list());
			throw std::runtime_error("cannot prepare a process");
		}
	}
	~InheritedHandles() { DeleteProcThreadAttributeList(list()); }
	InheritedHandles(const InheritedHandles&) = delete;
	InheritedHandles& operator=(const InheritedHandles&) = delete;

	[[nodiscard]] LPPROC_THREAD_ATTRIBUTE_LIST list() { return reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage_.data()); }

private:
	std::vector<HANDLE> handles_;
	std::vector<unsigned char> storage_;
};

std::string find_program(const LaunchSpec& spec) {
	const std::string& name = spec.argv.at(0);
	const std::optional<std::string> found = lapilli::process::find_executable(name, lapilli::process::env_get(spec.env, "PATH").value_or(""));
	if (!found) throw LaunchError(name, "ENOENT", kNotFoundCode);
	//.cmd は cmd.exe を通ってしまう
	if (lapilli::process::is_shell_script_name(*found)) throw LaunchError(name, "EINVAL", kInvalidCode);
	return *found;
}

}

struct LiveProcess::State {
	Pipe in;
	Pipe out;
	Pipe err;
	Handle job;			//閉じると、孫まで止まる (本体が先に落ちても残らない)
	Handle process;
	DWORD pid = 0;
};

LiveProcess::LiveProcess(const LaunchSpec& spec) : state_(std::make_unique<State>()) {
	State& state = *state_;
	const std::string program = find_program(spec);
	for (const HANDLE ours : { state.in.write.value, state.out.read.value, state.err.read.value }) SetHandleInformation(ours, HANDLE_FLAG_INHERIT, 0);
	state.job.value = CreateJobObjectW(nullptr, nullptr);
	if (state.job.value == nullptr) throw error_of(GetLastError(), spec.argv[0]);
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
	limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
	SetInformationJobObject(state.job.value, JobObjectExtendedLimitInformation, &limits, sizeof limits);

	InheritedHandles inherited({ state.in.read.value, state.out.write.value, state.err.write.value });
	STARTUPINFOEXW startup{};
	startup.StartupInfo.cb = sizeof startup;
	startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
	startup.StartupInfo.hStdInput = state.in.read.value;
	startup.StartupInfo.hStdOutput = state.out.write.value;
	startup.StartupInfo.hStdError = state.err.write.value;
	startup.lpAttributeList = inherited.list();
	std::vector<std::string> argv = spec.argv;
	argv[0] = program;
	std::wstring command = wide_text(lapilli::process::windows_command_line(argv));
	std::wstring variables = environment_block(spec.env);
	constexpr DWORD kFlags = CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW;
	PROCESS_INFORMATION info{};
	if (!CreateProcessW(wide(program).c_str(), command.data(), nullptr, nullptr, TRUE, kFlags, variables.data(), spec.cwd.c_str(), &startup.StartupInfo, &info)) {
		throw error_of(GetLastError(), spec.argv[0]);
	}
	state.process.value = info.hProcess;
	state.pid = info.dwProcessId;
	Handle thread;
	thread.value = info.hThread;
	if (!AssignProcessToJobObject(state.job.value, state.process.value)) {
		const DWORD code = GetLastError();
		TerminateProcess(state.process.value, 1);
		throw error_of(code, spec.argv[0]);
	}
	ResumeThread(thread.value);
	state.in.read.close();
	state.out.write.close();
	state.err.write.close();
}

LiveProcess::~LiveProcess() = default;

long LiveProcess::pid() const {
	return static_cast<long>(state_->pid);
}

std::optional<int> LiveProcess::communicate(std::string_view input, const Receive& receive, const std::function<bool()>& should_kill) {
	State& state = *state_;
	std::mutex receiving;		//2 つの出力を、受け取る側では 1 つずつ見る
	std::atomic<int> open_outputs{ 2 };
	const auto read_all = [&](HANDLE source, Output kind) {
		std::vector<char> buffer(kReadBytes);
		DWORD count = 0;
		while (ReadFile(source, buffer.data(), kReadBytes, &count, nullptr) && count > 0) {
			const std::lock_guard lock(receiving);
			receive(kind, { buffer.data(), count });
		}
		--open_outputs;
	};
	std::thread out_reader(read_all, state.out.read.value, Output::standard);
	std::thread err_reader(read_all, state.err.read.value, Output::error);
	std::thread writer([&state, input]() mutable {
		while (!input.empty()) {
			DWORD count = 0;
			const auto size = static_cast<DWORD>(std::min<std::size_t>(input.size(), kWriteBytes));
			if (!WriteFile(state.in.write.value, input.data(), size, &count, nullptr)) break;		//読まずに閉じられた
			input.remove_prefix(count);
		}
		state.in.write.close();
	});

	bool is_killed = false;
	while (WaitForSingleObject(state.process.value, kPollMs) != WAIT_OBJECT_0 || open_outputs > 0) {
		if (should_kill()) {
			TerminateJobObject(state.job.value, 1);
			is_killed = true;
			break;
		}
		if (WaitForSingleObject(state.process.value, 0) == WAIT_OBJECT_0) Sleep(kPollMs);
	}
	if (is_killed) {
		WaitForSingleObject(state.process.value, INFINITE);
		const auto give_up = std::chrono::steady_clock::now() + kDrainAfterKill;
		while (open_outputs > 0 && std::chrono::steady_clock::now() < give_up) Sleep(kPollMs);
	}
	//まだ待っている読み書きを終わらせる。呼んだ瞬間に待っていなければ効かないので、閉じるまで繰り返す
	const auto finish = [](std::thread& thread) {
		while (WaitForSingleObject(thread.native_handle(), kPollMs) != WAIT_OBJECT_0) CancelSynchronousIo(thread.native_handle());
		thread.join();
	};
	finish(out_reader);
	finish(err_reader);
	finish(writer);
	DWORD code = 0;
	GetExitCodeProcess(state.process.value, &code);
	if (is_killed) return std::nullopt;
	return static_cast<int>(code);
}

}
#endif
