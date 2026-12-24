// Domain: service-runtime
#ifndef _WIN32
#include "runtime/live_process.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <ctime>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace memoria::server::runtime {

namespace {

constexpr int kPollMs = 50;
constexpr std::size_t kReadBytes = 64 * 1024;
constexpr std::chrono::milliseconds kExitPoll{ 10 };
constexpr std::chrono::seconds kDrainAfterKill{ 1 };		//止めたあと、逃げた孫が出力を握っていても、これ以上は待たない
constexpr const char* kDefaultPath = "/usr/bin:/bin";

class Descriptor {
public:
	Descriptor() = default;
	Descriptor(const Descriptor&) = delete;
	Descriptor& operator=(const Descriptor&) = delete;
	~Descriptor() { close(); }

	void close() {
		if (value >= 0) ::close(value);
		value = -1;
	}

	int value = -1;
};

struct Pipe {
	Pipe() {
		std::array<int, 2> ends{};
		if (::pipe2(ends.data(), O_CLOEXEC) != 0) throw std::runtime_error("cannot make a pipe");
		read.value = ends[0];
		write.value = ends[1];
	}

	Descriptor read;
	Descriptor write;
};

//読まずに終わったプログラムへ書いても、本体が SIGPIPE で落ちないようにする
class IgnoreBrokenPipe {
public:
	IgnoreBrokenPipe() {
		sigemptyset(&pipe_);
		sigaddset(&pipe_, SIGPIPE);
		pthread_sigmask(SIG_BLOCK, &pipe_, &before_);
	}
	~IgnoreBrokenPipe() {
		const timespec no_wait{};
		while (sigtimedwait(&pipe_, nullptr, &no_wait) > 0) {}
		pthread_sigmask(SIG_SETMASK, &before_, nullptr);
	}
	IgnoreBrokenPipe(const IgnoreBrokenPipe&) = delete;
	IgnoreBrokenPipe& operator=(const IgnoreBrokenPipe&) = delete;

private:
	sigset_t pipe_{};
	sigset_t before_{};
};

const char* name_of(int error) {
	switch (error) {
	case ENOENT: return "ENOENT";
	case EACCES: return "EACCES";
	case ENOTDIR: return "ENOTDIR";
	case ENOEXEC: return "ENOEXEC";
	case E2BIG: return "E2BIG";
	case EAGAIN: return "EAGAIN";
	case ENOMEM: return "ENOMEM";
	default: return "EUNKNOWN";
	}
}

std::vector<char*> pointers_to(std::vector<std::string>& texts) {
	std::vector<char*> out;
	out.reserve(texts.size() + 1);
	for (std::string& text : texts) out.push_back(text.data());
	out.push_back(nullptr);
	return out;
}

//自分だけのプロセスの組で起こす (組ごと止められるように)
int spawn_group(pid_t& pid, const std::string& program, const LaunchSpec& spec, const Pipe& in, const Pipe& out, const Pipe& err) {
	posix_spawn_file_actions_t actions;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, in.read.value, STDIN_FILENO);
	posix_spawn_file_actions_adddup2(&actions, out.write.value, STDOUT_FILENO);
	posix_spawn_file_actions_adddup2(&actions, err.write.value, STDERR_FILENO);
	posix_spawn_file_actions_addchdir_np(&actions, spec.cwd.c_str());
	posix_spawnattr_t attributes;
	posix_spawnattr_init(&attributes);
	sigset_t defaults;
	sigemptyset(&defaults);
	for (const int signal : { SIGPIPE, SIGINT, SIGTERM, SIGHUP }) sigaddset(&defaults, signal);
	sigset_t no_mask;
	sigemptyset(&no_mask);
	posix_spawnattr_setflags(&attributes, static_cast<short>(POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK));
	posix_spawnattr_setpgroup(&attributes, 0);
	posix_spawnattr_setsigdefault(&attributes, &defaults);
	posix_spawnattr_setsigmask(&attributes, &no_mask);

	std::vector<std::string> arguments = spec.argv;
	std::vector<std::string> variables;
	for (const auto& [key, value] : spec.env) variables.push_back(key + "=" + value);
	const int error = posix_spawn(&pid, program.c_str(), &actions, &attributes, pointers_to(arguments).data(), pointers_to(variables).data());
	posix_spawn_file_actions_destroy(&actions);
	posix_spawnattr_destroy(&attributes);
	return error;
}

}

struct LiveProcess::State {
	Pipe in;
	Pipe out;
	Pipe err;
	pid_t pid = 0;
	bool is_reaped = false;

	void kill_all() const {
		::kill(-pid, SIGKILL);
		::kill(pid, SIGKILL);
	}

	int reap() {
		int status = 0;
		while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
		is_reaped = true;
		return status;
	}
};

LiveProcess::LiveProcess(const LaunchSpec& spec) : state_(std::make_unique<State>()) {
	const std::string& name = spec.argv.at(0);
	const std::string path = lapilli::process::env_get(spec.env, "PATH").value_or(kDefaultPath);
	const std::string program = name.find('/') == std::string::npos ? lapilli::process::find_executable(name, path).value_or("") : name;
	const int error = program.empty() ? ENOENT : spawn_group(state_->pid, program, spec, state_->in, state_->out, state_->err);
	if (error != 0) throw LaunchError(name, name_of(error), -error);
	state_->in.read.close();
	state_->out.write.close();
	state_->err.write.close();
}

LiveProcess::~LiveProcess() {
	if (!state_ || state_->pid <= 0 || state_->is_reaped) return;
	state_->kill_all();
	(void)state_->reap();
}

long LiveProcess::pid() const {
	return state_->pid;
}

std::optional<int> LiveProcess::communicate(std::string_view input, const Receive& receive, const std::function<bool()>& should_kill) {
	using Clock = std::chrono::steady_clock;
	const IgnoreBrokenPipe guard;
	Descriptor& in = state_->in.write;
	Descriptor& out = state_->out.read;
	Descriptor& err = state_->err.read;
	if (input.empty()) in.close();
	else ::fcntl(in.value, F_SETFL, ::fcntl(in.value, F_GETFL) | O_NONBLOCK);

	bool is_killed = false;
	Clock::time_point give_up{};
	const auto kill_if_asked = [&] {
		if (is_killed || !should_kill()) return;
		state_->kill_all();
		is_killed = true;
		give_up = Clock::now() + kDrainAfterKill;
	};
	std::vector<char> buffer(kReadBytes);
	const auto read_from = [&](Descriptor& source, Output kind) {
		const auto count = ::read(source.value, buffer.data(), buffer.size());
		if (count > 0) receive(kind, { buffer.data(), static_cast<std::size_t>(count) });
		else if (count == 0 || (errno != EINTR && errno != EAGAIN)) source.close();
	};
	while (out.value >= 0 || err.value >= 0) {
		kill_if_asked();
		if (is_killed && Clock::now() >= give_up) break;
		//閉じたもの (-1) は poll が無視する
		std::array<pollfd, 3> waiting = { { { out.value, POLLIN, 0 }, { err.value, POLLIN, 0 }, { in.value, POLLOUT, 0 } } };
		if (::poll(waiting.data(), waiting.size(), kPollMs) <= 0) continue;
		if (waiting[0].revents != 0) read_from(out, Output::standard);
		if (waiting[1].revents != 0) read_from(err, Output::error);
		if (waiting[2].revents != 0) {
			const auto count = ::write(in.value, input.data(), input.size());
			if (count > 0) input.remove_prefix(static_cast<std::size_t>(count));
			if (input.empty() || (count < 0 && errno != EAGAIN && errno != EINTR)) in.close();
		}
	}
	in.close();
	siginfo_t info{};
	//番号を使い回されないように、止め終わるまで回収しない
	while (!is_killed && ::waitid(P_PID, static_cast<id_t>(state_->pid), &info, WEXITED | WNOHANG | WNOWAIT) == 0 && info.si_pid == 0) {
		std::this_thread::sleep_for(kExitPoll);
		kill_if_asked();
	}
	const int status = state_->reap();
	if (is_killed || !WIFEXITED(status)) return std::nullopt;
	return WEXITSTATUS(status);
}

}
#endif
