// Domain: plugin-framework
#include "server_supervisor.hpp"

#include <exception>
#include <utility>

#include <memoria/shared/env.hpp>
#include <memoria/shared/path_text.hpp>

#include "own_server.hpp"

namespace memoria::desktop {

namespace {

using namespace std::chrono_literals;

//Electron 版と同じ待ち方
constexpr std::chrono::milliseconds kAlreadyRunning = 500ms;
constexpr std::chrono::milliseconds kStartUp = 25s;
constexpr std::chrono::milliseconds kWatchEvery = 2s;

}

ServerSupervisor::ServerSupervisor(int port, ServerSearch search, portus::Logger log, SupervisorEvents events)
	: port_(port), search_(std::move(search)), log_(std::move(log)), events_(std::move(events)) {}

ServerSupervisor::~ServerSupervisor() {
	finish_thread();
}

void ServerSupervisor::start() {
	thread_ = std::thread([this] {
		try {
			run();
		} catch (const std::exception& error) {
			log_.error(std::string("watching the server failed: ") + error.what());
		}
	});
}

void ServerSupervisor::watch() {
	{
		const std::lock_guard lock(mutex_);
		is_watching_ = true;
	}
	woken_.notify_all();
}

void ServerSupervisor::stop(std::chrono::milliseconds patience) {
	finish_thread();
	if (!server_) return;
	if (server_->stop(patience)) log_.info("the server has stopped");
	else log_.warn("the server did not stop in time and was ended");
}

std::optional<DWORD> ServerSupervisor::server_exit_code() const {
	return server_ ? server_->exit_code() : std::nullopt;
}

void ServerSupervisor::finish_thread() {
	{
		const std::lock_guard lock(mutex_);
		*is_stopping_ = true;
	}
	woken_.notify_all();
	if (thread_.joinable()) thread_.join();
}

bool ServerSupervisor::pause(std::chrono::milliseconds time) {
	std::unique_lock lock(mutex_);
	return !woken_.wait_for(lock, time, [this] { return is_stopping_->load(); });
}

bool ServerSupervisor::wait_for_answer(std::chrono::milliseconds limit) {
	return wait_until_answers(limit, [this] { return server_answers(port_, is_stopping_); }, [this](std::chrono::milliseconds time) {
		return pause(time) && (!server_ || server_->is_running());		//起こした本体がもう終わっていれば、待っても無駄
	});
}

void ServerSupervisor::launch() {
	if (!search_.found) {
		log_.warn(search_.missing + " — waiting for a server started elsewhere");
		return;
	}
	const ServerLayout& layout = *search_.found;
	try {
		server_ = std::make_unique<ServerProcess>(layout, server_environment(shared::read_env, port_, usual_git_bash_places(shared::read_env)));
	} catch (const std::exception& error) {
		launch_failure_ = error.what();
		log_.error(launch_failure_ + " (" + shared::utf8_from_path(layout.program) + ")");
		return;
	}
	log_.info("started the server (pid " + std::to_string(server_->id()) + ") in " + shared::utf8_from_path(layout.working_dir) + ", port " + std::to_string(port_));
}

std::string ServerSupervisor::why_silent() const {
	if (!search_.found) return search_.missing;
	if (!launch_failure_.empty()) return launch_failure_;
	if (const std::optional<DWORD> code = server_exit_code()) return "本体が終了コード " + std::to_string(*code) + " で終わりました。";
	return {};
}

void ServerSupervisor::look_after_start() {
	if (wait_for_answer(kAlreadyRunning)) {
		log_.info("a server is already running on port " + std::to_string(port_) + "; sharing it");
		events_.on_ready();
		return;
	}
	if (*is_stopping_) return;
	launch();
	const bool is_ready = server_ && wait_for_answer(kStartUp);		//起こせなかったら待たずに知らせ、よそで起きるのを見張る
	if (*is_stopping_) return;
	if (is_ready) {
		events_.on_ready();
		return;
	}
	log_.warn("the server on port " + std::to_string(port_) + " does not answer");
	events_.on_silent(search_.found ? NoticeKind::server_silent : NoticeKind::server_missing, why_silent());
	watch();
}

void ServerSupervisor::run() {
	look_after_start();
	while (true) {
		{
			std::unique_lock lock(mutex_);
			woken_.wait(lock, [this] { return is_stopping_->load() || is_watching_; });
			if (*is_stopping_) return;
		}
		if (!pause(kWatchEvery)) return;
		if (!server_answers(port_, is_stopping_)) continue;
		{
			const std::lock_guard lock(mutex_);
			is_watching_ = false;
		}
		events_.on_ready();
	}
}

}
