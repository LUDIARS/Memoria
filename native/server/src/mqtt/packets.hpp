// Domain: location-and-presence
#pragma once
//MQTT 3.1.1 (と 3.1) のパケットのうち、broker が受けるものの読み方と、返すものの書き方。
//固定ヘッダと PUBLISH は Portus のものを使う
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <portus/mqtt.hpp>

namespace memoria::server::mqtt {

struct Connect {
	bool is_supported = true;		//知らない版なら false。ほかの項目は入らない
	std::string client_id;
	int keep_alive_s = 0;			//0 なら見張らない
	std::string username;
	std::string password;
};

enum class ConnectAnswer : unsigned char { accepted = 0, unsupported_version = 1, bad_login = 4 };

//形が違えば portus::MqttProtocolError
[[nodiscard]] Connect decode_connect(const portus::MqttPacket& packet);

struct TopicRequest {
	std::uint16_t packet_id = 0;
	std::size_t topics = 0;
};
[[nodiscard]] TopicRequest decode_subscribe(const portus::MqttPacket& packet);
[[nodiscard]] TopicRequest decode_unsubscribe(const portus::MqttPacket& packet);
//本文が番号だけのもの (PUBREL など)
[[nodiscard]] std::uint16_t decode_packet_id(const portus::MqttPacket& packet);

[[nodiscard]] std::string encode_connack(ConnectAnswer answer);
//topics 個のどれも QoS 0 で認める
[[nodiscard]] std::string encode_suback(const TopicRequest& request);
[[nodiscard]] std::string encode_unsuback(std::uint16_t packet_id);
[[nodiscard]] std::string encode_pubrec(std::uint16_t packet_id);
[[nodiscard]] std::string encode_pubcomp(std::uint16_t packet_id);
[[nodiscard]] std::string encode_pingresp();

}
