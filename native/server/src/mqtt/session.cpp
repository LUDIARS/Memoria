// Domain: location-and-presence
#include "mqtt/session.hpp"

#include <portus/crypto.hpp>

#include "mqtt/packets.hpp"

namespace memoria::server::mqtt {

using portus::MqttPacket;
using portus::MqttProtocolError;
using portus::MqttType;

namespace {

constexpr std::chrono::seconds kFarewell{ 5 };		//切ると決めてから、相手が閉じるのを待つ長さ

}

Session::Reaction Session::receive(std::string_view chunk, Clock::time_point now) {
	last_heard_ = now;
	Reaction reaction;
	for (const MqttPacket& packet : parser_.push(chunk)) {
		handle(packet, reaction);
		if (reaction.is_over) break;
	}
	if (reaction.is_over) patience_ = kFarewell;
	return reaction;
}

bool Session::is_silent(Clock::time_point now) const {
	return patience_.count() > 0 && now - last_heard_ > patience_;
}

void Session::handle(const MqttPacket& packet, Reaction& reaction) {
	if (is_connected_ == (packet.type == MqttType::Connect)) throw MqttProtocolError(is_connected_ ? "second CONNECT" : "CONNECT expected");
	switch (packet.type) {
		case MqttType::Connect: connect(packet, reaction); return;
		case MqttType::Publish: take_message(packet, reaction); return;
		case MqttType::Pubrel: {
			const std::uint16_t id = decode_packet_id(packet);
			unreleased_.erase(id);
			reaction.reply += encode_pubcomp(id);
			return;
		}
		//位置を受けるだけの broker なので、購読は認めるが、何も配らない (断ると、つながらないと判断する端末がある)
		case MqttType::Subscribe: reaction.reply += encode_suback(decode_subscribe(packet)); return;
		case MqttType::Unsubscribe: reaction.reply += encode_unsuback(decode_unsubscribe(packet).packet_id); return;
		case MqttType::Pingreq: reaction.reply += encode_pingresp(); return;
		case MqttType::Disconnect: reaction.is_over = true; return;
		case MqttType::Puback: case MqttType::Pubrec: case MqttType::Pubcomp: return;		//何も送っていないので、待っていない
		case MqttType::Connack: case MqttType::Suback: case MqttType::Unsuback: case MqttType::Pingresp: break;
	}
	throw MqttProtocolError("unexpected packet");
}

void Session::connect(const MqttPacket& packet, Reaction& reaction) {
	Connect request = decode_connect(packet);
	const ConnectAnswer answer = !request.is_supported ? ConnectAnswer::unsupported_version
		: is_allowed(request.username, request.password) ? ConnectAnswer::accepted : ConnectAnswer::bad_login;
	reaction.reply += encode_connack(answer);
	reaction.is_over = answer != ConnectAnswer::accepted;
	is_connected_ = !reaction.is_over;
	client_id_ = std::move(request.client_id);
	patience_ = std::chrono::milliseconds(request.keep_alive_s * 1500);
}

void Session::take_message(const MqttPacket& packet, Reaction& reaction) {
	const portus::MqttPublish message = portus::decode_mqtt_publish(packet);
	const bool is_new = message.qos < 2 || unreleased_.insert(message.packet_id).second;
	if (is_new) on_message_(message.topic, message.payload);
	if (message.qos == 1) reaction.reply += portus::encode_mqtt_puback(message.packet_id);
	if (message.qos == 2) reaction.reply += encode_pubrec(message.packet_id);
}

bool Session::is_allowed(const std::string& username, const std::string& password) const {
	if (login_.username.empty() && login_.password.empty()) return true;
	const bool is_username_right = portus::constant_time_equal(username, login_.username);
	const bool is_password_right = portus::constant_time_equal(password, login_.password);
	return is_username_right && is_password_right;
}

}
