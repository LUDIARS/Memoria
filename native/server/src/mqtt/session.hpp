// Domain: location-and-presence
#pragma once
//broker につないできた 1 台とのやりとり。ソケットは知らない
#include <chrono>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <string_view>

#include <portus/mqtt.hpp>

#include "mqtt/settings.hpp"

namespace memoria::server::mqtt {

//topic と本文は、呼ばれている間だけ使える
using Receive = std::function<void(std::string_view topic, std::string_view payload)>;

class Session {
public:
	using Clock = std::chrono::steady_clock;

	//login と on_message は、これより長く生きること
	Session(const Login& login, const Receive& on_message, Clock::time_point now) : login_(login), on_message_(on_message), last_heard_(now) {}

	struct Reaction {
		std::string reply;
		bool is_over = false;		//返事を送ったら切る
	};
	//届いたバイト列を読む。形の違うものは portus::MqttProtocolError (返事をせずに切る)
	[[nodiscard]] Reaction receive(std::string_view chunk, Clock::time_point now);

	[[nodiscard]] bool is_connected() const { return is_connected_; }
	[[nodiscard]] const std::string& client_id() const { return client_id_; }
	//名乗らないまま、または約束の間隔 (keep alive) の 1.5 倍を過ぎても、何も届かない
	[[nodiscard]] bool is_silent(Clock::time_point now) const;

private:
	void handle(const portus::MqttPacket& packet, Reaction& reaction);
	void connect(const portus::MqttPacket& packet, Reaction& reaction);
	void take_message(const portus::MqttPacket& packet, Reaction& reaction);
	[[nodiscard]] bool is_allowed(const std::string& username, const std::string& password) const;

	const Login& login_;
	const Receive& on_message_;
	portus::MqttPacketParser parser_{ kMaxPacketBytes };
	Clock::time_point last_heard_;
	std::chrono::milliseconds patience_ = std::chrono::seconds(30);		//名乗るまで
	bool is_connected_ = false;
	std::string client_id_;
	std::set<std::uint16_t> unreleased_;		//QoS 2 で受け取り、相手の確かめ (PUBREL) を待っている番号。送り直しを 2 度数えない

	static constexpr std::size_t kMaxPacketBytes = 256 * 1024;
};

}
