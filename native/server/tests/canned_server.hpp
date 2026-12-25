// Domain: native-foundation
#pragma once
//テスト用の相手: 決めた文字列を順に返すだけの HTTP サーバ (127.0.0.1)。届いた要求を覚えておく
#include <atomic>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <portus/socket.hpp>

#include "js/ascii_integer.hpp"

namespace memoria::server::testing_support {

//Thread-safety: thread-compatible。requests だけは、中のスレッドが返している間も、どのスレッドから呼んでもよい
class CannedServer {
public:
	//responses は、来た接続へ順に返す。空文字列は「何も返さずに待たせる」
	explicit CannedServer(std::vector<std::string> responses) : responses_(std::move(responses)) {
		listen();
		thread_ = std::thread([this] { serve(); });
	}
	//届いた要求の全文から返事を決める。何本かが並んで聞きに来る相手の代わり
	template <std::invocable<const std::string&> F>
	explicit CannedServer(F answer) : answer_(std::move(answer)) {
		listen();
		thread_ = std::thread([this] {
			while (serve_one([this](const std::string& request) { return answer_(request); })) {}
			close_silent();
		});
	}
	~CannedServer() {
		stopping_ = true;
		thread_.join();
		portus::close_socket(listener_.fd);
	}
	CannedServer(const CannedServer&) = delete;
	CannedServer& operator=(const CannedServer&) = delete;

	[[nodiscard]] int port() const { return listener_.port; }
	[[nodiscard]] std::vector<std::string> requests() {
		const std::lock_guard lock(mutex_);
		return requests_;
	}

private:
	static constexpr int kPollMs = 20;

	void listen() {
		portus::net_init();
		listener_ = portus::listen_tcp("127.0.0.1", 0);
	}

	void serve() {
		for (const std::string& response : responses_) {
			if (!serve_one([&](const std::string&) { return response; })) break;
		}
		while (!stopping_) std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
		close_silent();
	}

	//接続 1 つに返す。終わるときは false
	bool serve_one(const std::function<std::string(const std::string& request)>& answer) {
		portus::socket_t peer = portus::kInvalidSocket;
		while (!stopping_ && peer == portus::kInvalidSocket) {
			if (portus::wait_socket(listener_.fd, portus::kRead, kPollMs) != 0) peer = portus::accept_tcp(listener_.fd, nullptr);
		}
		if (stopping_) return false;
		const std::string response = answer(receive(peer));
		send(peer, response);
		if (response.empty()) silent_.push_back(peer);
		else portus::close_socket(peer);
		return true;
	}

	void close_silent() {
		for (const portus::socket_t peer : silent_) portus::close_socket(peer);
	}

	//本文まで届いたか。読み残したまま閉じると、返した文が相手に届く前に捨てられることがある (Windows でまれに起きる)
	[[nodiscard]] static bool is_whole(const std::string& request) {
		constexpr std::string_view kBlank = "\r\n\r\n";
		constexpr std::string_view kLength = "\r\nContent-Length: ";
		const std::size_t head = request.find(kBlank);
		if (head == std::string::npos) return false;
		const std::size_t length = request.find(kLength);
		if (length == std::string::npos || length > head) return true;
		const std::size_t from = length + kLength.size();
		const auto body = js::parse_ascii_integer<std::size_t>(std::string_view(request).substr(from, request.find("\r\n", from) - from));
		return body && request.size() >= head + kBlank.size() + *body;
	}

	std::string receive(portus::socket_t peer) {
		std::string request;
		char buffer[4096];
		while (!stopping_ && !is_whole(request)) {
			if (portus::wait_socket(peer, portus::kRead, kPollMs) == 0) continue;
			const long received = portus::socket_recv(peer, buffer, sizeof buffer);
			if (received <= 0) break;
			request.append(buffer, static_cast<std::size_t>(received));
		}
		const std::lock_guard lock(mutex_);
		requests_.push_back(request);
		return request;
	}

	void send(portus::socket_t peer, const std::string& response) {
		std::size_t sent = 0;
		while (!stopping_ && sent < response.size()) {
			const long written = portus::socket_send(peer, response.data() + sent, response.size() - sent);
			if (written > 0) sent += static_cast<std::size_t>(written);
			else if (!portus::last_error_would_block()) break;
			else portus::wait_socket(peer, portus::kWrite, kPollMs);
		}
	}

	std::vector<std::string> responses_;
	std::function<std::string(const std::string& request)> answer_;
	std::vector<portus::socket_t> silent_;			//返事をしないまま待たせている相手
	portus::Listener listener_;
	std::atomic<bool> stopping_{ false };
	std::mutex mutex_;
	std::vector<std::string> requests_;
	std::thread thread_;
};

}
