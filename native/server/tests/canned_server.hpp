#pragma once
//テスト用の相手: 決めた文字列を順に返すだけの HTTP サーバ (127.0.0.1)。届いた要求を覚えておく
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <portus/socket.hpp>

namespace memoria::server::testing_support {

class CannedServer {
public:
	//responses は、来た接続へ順に返す。空文字列は「何も返さずに待たせる」
	explicit CannedServer(std::vector<std::string> responses) : responses_(std::move(responses)) {
		portus::net_init();
		listener_ = portus::listen_tcp("127.0.0.1", 0);
		thread_ = std::thread([this] { serve(); });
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

	void serve() {
		std::vector<portus::socket_t> open;
		for (const std::string& response : responses_) {
			portus::socket_t peer = portus::kInvalidSocket;
			while (!stopping_ && peer == portus::kInvalidSocket) {
				if (portus::wait_socket(listener_.fd, portus::kRead, kPollMs) != 0) peer = portus::accept_tcp(listener_.fd, nullptr);
			}
			if (stopping_) break;
			receive(peer);
			send(peer, response);
			if (response.empty()) open.push_back(peer);
			else portus::close_socket(peer);
		}
		while (!stopping_) std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
		for (const portus::socket_t peer : open) portus::close_socket(peer);
	}

	void receive(portus::socket_t peer) {
		std::string request;
		char buffer[4096];
		while (!stopping_ && request.find("\r\n\r\n") == std::string::npos) {
			if (portus::wait_socket(peer, portus::kRead, kPollMs) == 0) continue;
			const long received = portus::socket_recv(peer, buffer, sizeof buffer);
			if (received <= 0) break;
			request.append(buffer, static_cast<std::size_t>(received));
		}
		const std::lock_guard lock(mutex_);
		requests_.push_back(std::move(request));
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
	portus::Listener listener_;
	std::atomic<bool> stopping_{ false };
	std::mutex mutex_;
	std::vector<std::string> requests_;
	std::thread thread_;
};

}
