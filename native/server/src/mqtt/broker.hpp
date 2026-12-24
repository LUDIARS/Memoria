// Domain: location-and-presence
#pragma once
//内蔵の MQTT broker (server/mqtt/broker.ts の aedes)。端末の OwnTracks が直接つなぎ、位置を送ってくる。
//受けるだけで、ほかの端末へは配らない
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include <portus/event_loop.hpp>
#include <portus/log.hpp>
#include <portus/socket.hpp>
#include <portus/tcp_conn.hpp>

#include "mqtt/session.hpp"
#include "mqtt/settings.hpp"

namespace memoria::server::mqtt {

//作るのと壊すのを含めて、すべてループのスレッドから使う
class Broker {
public:
	//待ち受けられなければ std::runtime_error。on_message はループのスレッドで呼ばれ、戻ってから受け取りの返事をする
	Broker(portus::EventLoop& loop, BrokerSettings settings, Receive on_message, portus::Logger log);
	~Broker();
	Broker(const Broker&) = delete;
	Broker& operator=(const Broker&) = delete;

	[[nodiscard]] int port() const { return listener_.port; }

private:
	struct Peer {
		std::shared_ptr<portus::TcpConn> socket;
		Session session;
	};

	void accept();
	void receive(std::uint64_t id, std::string_view chunk);
	void welcome(std::uint64_t id, const std::string& client_id);
	void drop_silent();

	portus::EventLoop& loop_;
	const BrokerSettings settings_;
	const Receive on_message_;
	const portus::Logger log_;
	portus::Listener listener_;
	std::uint64_t watch_ = 0;
	std::uint64_t next_id_ = 1;
	std::map<std::uint64_t, Peer> peers_;
};

}
