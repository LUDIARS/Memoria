// Domain: location-and-presence
#include "mqtt/packets.hpp"

#include <string_view>

#include <portus/util.hpp>

namespace memoria::server::mqtt {

using portus::MqttPacket;
using portus::MqttProtocolError;
using portus::MqttType;

namespace {

constexpr unsigned kReservedFlag = 0x01;
constexpr unsigned kWillFlag = 0x04;
constexpr unsigned kPasswordFlag = 0x40;
constexpr unsigned kUsernameFlag = 0x80;
constexpr unsigned kMaxQos = 2;

//パケットの中身を、前から順に読む
class Reader {
public:
	explicit Reader(std::string_view bytes) : rest_(bytes) {}

	[[nodiscard]] bool is_done() const { return rest_.empty(); }

	unsigned byte() { return static_cast<unsigned char>(take(1).front()); }
	std::uint16_t number() {
		const unsigned high = byte();
		return static_cast<std::uint16_t>(high << 8 | byte());
	}
	std::string_view bytes() { return take(number()); }
	std::string text() {
		const std::string_view found = bytes();
		if (!portus::utf8_valid(found) || found.find('\0') != std::string_view::npos) throw MqttProtocolError("invalid UTF-8 string");
		return std::string(found);
	}

private:
	std::string_view take(std::size_t count) {
		if (rest_.size() < count) throw MqttProtocolError("truncated packet");
		const std::string_view found = rest_.substr(0, count);
		rest_.remove_prefix(count);
		return found;
	}

	std::string_view rest_;
};

std::uint16_t packet_id_of(Reader& reader) {
	const std::uint16_t id = reader.number();
	if (id == 0) throw MqttProtocolError("packet id must not be 0");
	return id;
}

TopicRequest decode_topics(const MqttPacket& packet, bool has_qos) {
	Reader reader(packet.body);
	TopicRequest request{ .packet_id = packet_id_of(reader) };
	while (!reader.is_done()) {
		if (reader.text().empty()) throw MqttProtocolError("empty topic filter");
		if (has_qos && reader.byte() > kMaxQos) throw MqttProtocolError("invalid QoS");
		++request.topics;
	}
	if (request.topics == 0) throw MqttProtocolError("no topic filter");
	return request;
}

std::string encode(MqttType type, const std::string& body) {
	return static_cast<char>(static_cast<unsigned>(type) << 4) + portus::encode_mqtt_remaining_length(body.size()) + body;
}

std::string id_bytes(std::uint16_t id) {
	return { static_cast<char>(id >> 8), static_cast<char>(id & 0xFF) };
}

}

Connect decode_connect(const MqttPacket& packet) {
	constexpr unsigned kVersion311 = 4;
	constexpr unsigned kVersion31 = 3;
	Reader reader(packet.body);
	const std::string protocol = reader.text();
	if (protocol != "MQTT" && protocol != "MQIsdp") throw MqttProtocolError("unknown protocol");
	Connect out;
	if (reader.byte() != (protocol == "MQTT" ? kVersion311 : kVersion31)) {
		out.is_supported = false;
		return out;
	}
	const unsigned flags = reader.byte();
	const bool has_username = (flags & kUsernameFlag) != 0;
	const bool has_password = (flags & kPasswordFlag) != 0;
	if ((flags & kReservedFlag) != 0 || (has_password && !has_username)) throw MqttProtocolError("invalid CONNECT flags");
	out.keep_alive_s = reader.number();
	out.client_id = reader.text();
	if ((flags & kWillFlag) != 0) {		//切れたときの伝言は誰にも配らないので、読み飛ばす
		(void)reader.text();
		(void)reader.bytes();
	}
	if (has_username) out.username = reader.text();
	if (has_password) out.password = reader.bytes();
	return out;
}

TopicRequest decode_subscribe(const MqttPacket& packet) {
	return decode_topics(packet, true);
}

TopicRequest decode_unsubscribe(const MqttPacket& packet) {
	return decode_topics(packet, false);
}

std::uint16_t decode_packet_id(const MqttPacket& packet) {
	Reader reader(packet.body);
	return packet_id_of(reader);
}

std::string encode_connack(ConnectAnswer answer) {
	return encode(MqttType::Connack, { '\0', static_cast<char>(answer) });		//前の続き (session) は持たない
}

std::string encode_suback(const TopicRequest& request) {
	return encode(MqttType::Suback, id_bytes(request.packet_id) + std::string(request.topics, '\0'));
}

std::string encode_unsuback(std::uint16_t packet_id) {
	return encode(MqttType::Unsuback, id_bytes(packet_id));
}

std::string encode_pubrec(std::uint16_t packet_id) {
	return encode(MqttType::Pubrec, id_bytes(packet_id));
}

std::string encode_pubcomp(std::uint16_t packet_id) {
	return encode(MqttType::Pubcomp, id_bytes(packet_id));
}

std::string encode_pingresp() {
	return encode(MqttType::Pingresp, "");
}

}
