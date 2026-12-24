// Domain: location-and-presence
//本物の端末に近い相手 (mqtt.js・mosquitto_pub) との見比べは native/parity/cases/mqtt.mjs。ここは、パケットの細かい所と、止まり方
#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

#include <portus/socket.hpp>

#include "mqtt/location_message.hpp"
#include "mqtt/packets.hpp"
#include "mqtt/service.hpp"
#include "mqtt/session.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace std::string_literals;
using mqtt::Session;

namespace {

const Session::Clock::time_point kStart = Session::Clock::now();
constexpr const char* kLocation = R"({"_type":"location","lat":35.5,"lon":139.5,"tst":1767312000,"acc":5,"vel":3.5,"conn":"w"})";

std::string text(const std::string& content) {
	return std::string{ static_cast<char>(content.size() >> 8), static_cast<char>(content.size() & 0xFF) } + content;
}

std::string packet(int first_byte, const std::string& body) {
	return static_cast<char>(first_byte) + portus::encode_mqtt_remaining_length(body.size()) + body;
}

std::string publish(int qos, const std::string& topic, const std::string& payload, char id = 7) {
	return packet(0x30 | qos << 1, text(topic) + (qos > 0 ? std::string{ '\0', id } : "") + payload);
}

struct Fixture {
	mqtt::Login login;
	std::vector<std::string> heard;
	mqtt::Receive on_message = [this](std::string_view topic, std::string_view payload) { heard.push_back(std::string(topic) + "=" + std::string(payload)); };
	Session session{ login, on_message, kStart };

	std::string send(const std::string& bytes) { return session.receive(bytes, kStart).reply; }
	void connect() { (void)send(portus::encode_mqtt_connect("phone", login.username, login.password, 10)); }
};

}

TEST(mqtt_messages, "MQTT: QoS 0〜2 の文を 1 度ずつ受け、それぞれの返事をする") {
	Fixture f;
	CHECK_STR(f.send(portus::encode_mqtt_connect("phone", "", "", 10)), "\x20\x02\x00\x00"s);
	CHECK(f.session.is_connected());
	CHECK_STR(f.session.client_id(), "phone");
	const std::string all = publish(0, "a/b", "0") + publish(1, "a/b", "1") + publish(2, "a/b", "2") + publish(2, "a/b", "2");
	std::string replies;
	for (const char byte : all) replies += f.send({ byte });		//1 バイトずつ届いてもよい
	CHECK_STR(replies, "\x40\x02\x00\x07"s "\x50\x02\x00\x07"s "\x50\x02\x00\x07"s);
	CHECK_EQ(f.heard, (std::vector<std::string>{ "a/b=0", "a/b=1", "a/b=2" }));
	CHECK_STR(f.send(packet(0x62, "\x00\x07"s)), "\x70\x02\x00\x07"s);
	(void)f.send(publish(2, "a/b", "次"));
	CHECK_EQ(f.heard.size(), std::size_t{ 4 });
}

TEST(mqtt_other_packets, "MQTT: 購読は認めるだけ、間を空けた知らせに答え、別れの挨拶で切る") {
	Fixture f;
	f.connect();
	CHECK_STR(f.send(packet(0x82, "\x00\x05"s + text("a/+") + "\x01" + text("#") + "\x02")), "\x90\x04\x00\x05\x00\x00"s);
	CHECK_STR(f.send(packet(0xA2, "\x00\x06"s + text("a/+"))), "\xB0\x02\x00\x06"s);
	CHECK_STR(f.send(portus::encode_mqtt_pingreq()), "\xD0\x00"s);
	CHECK(f.session.receive(portus::encode_mqtt_disconnect() + publish(0, "a", "後"), kStart).is_over);
	CHECK(f.heard.empty());
}

TEST(mqtt_login, "MQTT: 名前と合言葉が違えば 4 を返して切る。知らない版は 1") {
	for (const auto& [user, password, is_right] : { std::tuple("me", "secret", true), std::tuple("me", "other", false), std::tuple("you", "secret", false), std::tuple("", "", false) }) {
		Fixture f;
		f.login = { "me", "secret" };
		const Session::Reaction reaction = f.session.receive(portus::encode_mqtt_connect("x", user, password, 0), kStart);
		CHECK_STR(reaction.reply, is_right ? "\x20\x02\x00\x00"s : "\x20\x02\x00\x04"s);
		CHECK_EQ(reaction.is_over, !is_right);
	}
	Fixture f;
	const Session::Reaction reaction = f.session.receive(packet(0x10, text("MQTT") + "\x05\x02\x00\x00\x00"s), kStart);
	CHECK_STR(reaction.reply, "\x20\x02\x00\x01"s);
	CHECK(reaction.is_over);
}

TEST(mqtt_connect_shapes, "MQTT: 伝言 (will) と 3.1 の名乗りも読む") {
	Fixture f;
	CHECK_STR(f.send(packet(0x10, text("MQIsdp") + "\x03\x2E\x00\x3C"s + text("古い端末") + text("owntracks/a/b") + text("{\"_type\":\"lwt\"}"))), "\x20\x02\x00\x00"s);
	CHECK_STR(f.session.client_id(), "古い端末");
}

TEST(mqtt_broken_packets, "MQTT: 形の違うものは断る") {
	for (const std::string& bytes : { publish(0, "a", "x"), portus::encode_mqtt_pingreq(), "GET / HTTP/1.1\r\n"s, packet(0x10, ""), packet(0x10, text("MQTT") + "\x04"s), packet(0x10, text("HTTP") + "\x04\x02\x00\x00\x00\x00"s),
			packet(0x10, text("MQTT") + "\x04\x03\x00\x00\x00\x00"s), packet(0x10, text("MQTT") + "\x04\x42\x00\x00\x00\x00\x00\x01x"s), "\x10\xFF\xFF\xFF\x7F"s }) {
		Fixture f;
		CHECK_THROWS(f.send(bytes));
	}
	for (const std::string& bytes : { portus::encode_mqtt_connect("again", "", "", 0), publish(0, "a/+", "x"), publish(1, "a", "x", '\0'), packet(0x82, "\x00\x01"s), packet(0x82, "\x00\x01"s + text("a")), packet(0x82, "\x00\x01"s + text("a") + "\x03"),
			packet(0x20, "\x00\x00"s), packet(0x62, "\x00"s), packet(0x32, text("a") + "\x00"s) }) {
		Fixture f;
		f.connect();
		CHECK_THROWS(f.send(bytes));
	}
}

TEST(mqtt_silence, "MQTT: 名乗らない相手は 30 秒、つないだ相手は約束の 1.5 倍で切る") {
	using std::chrono::milliseconds;
	Fixture f;
	CHECK(!f.session.is_silent(kStart + milliseconds(30'000)));
	CHECK(f.session.is_silent(kStart + milliseconds(30'001)));
	f.connect();
	CHECK(!f.session.is_silent(kStart + milliseconds(15'000)));
	CHECK(f.session.is_silent(kStart + milliseconds(15'001)));
	Fixture patient;
	(void)patient.send(portus::encode_mqtt_connect("x", "", "", 0));
	CHECK(!patient.session.is_silent(kStart + std::chrono::hours(24)));
}

//期待値は Node 版の topicLooksLikeOwntracks の結果
TEST(mqtt_topics, "MQTT: 受ける topic の形") {
	CHECK(mqtt::matches_topic("owntracks/me/phone", "owntracks/+/+"));
	CHECK(!mqtt::matches_topic("owntracks/me/phone/event", "owntracks/+/+"));
	CHECK(!mqtt::matches_topic("owntracks/me", "owntracks/+/+"));
	CHECK(mqtt::matches_topic("owntracks/me/phone/event", "owntracks/#"));
	CHECK(mqtt::matches_topic("owntracks", "owntracks/#"));
	CHECK(mqtt::matches_topic("owntracks/me/", "owntracks/+/+"));
	CHECK(!mqtt::matches_topic("other/me/phone", "owntracks/+/+"));
	CHECK(mqtt::matches_topic("x", "#"));
	CHECK(!mqtt::matches_topic("x", ""));
}

TEST(mqtt_location, "MQTT: 位置だけを読む") {
	const locations::Fix fix = mqtt::read_location("owntracks/a/phone", kLocation, "me").value();
	CHECK_STR(fix.user_id + "/" + fix.device_id.value() + "/" + fix.recorded_at, "me/phone/2026-01-02T00:00:00.000Z");
	CHECK_EQ(fix.velocity_kmh, std::optional(3.5));
	CHECK_STR(fix.raw_json.value(), kLocation);
	CHECK(!mqtt::read_location("owntracks/a", kLocation, "me"));
	CHECK(!mqtt::read_location("owntracks/a/b", R"({"_type":"lwt","tst":1})", "me"));
	CHECK(!mqtt::read_location("owntracks/a/b", "{", "me"));
	CHECK_THROWS(mqtt::read_location("owntracks/a/b", R"({"_type":"location","lat":1,"lon":1,"tst":1e30})", "me"));
}

TEST(mqtt_service, "MQTT: つないだまま本体が止まれる。待ち受けられなくても本体は動く") {
	portus::net_init();
	const portus::Listener probe = portus::listen_tcp("127.0.0.1", 0);
	const std::string port = std::to_string(probe.port);
	const auto env = [&](const char* name) -> std::optional<std::string> {
		const std::string_view key = name;
		if (key == "MEMORIA_MQTT_BROKER_PORT") return port;
		if (key == "MEMORIA_MQTT_BROKER_HOST") return "127.0.0.1";
		return std::nullopt;
	};
	std::atomic<int> delivered = 0;
	const auto deliver = [&](const locations::Fix&) {
		if (++delivered == 1) throw std::runtime_error("書けない");		//1 つ書けなくても続ける
	};
	{
		mqtt::Service blocked(env, deliver, {});
		blocked.start();		//番地がふさがっている
	}
	portus::close_socket(probe.fd);
	mqtt::Service service(env, deliver, {});
	service.start();
	const portus::socket_t phone = portus::connect_tcp("127.0.0.1", probe.port, 5000);
	const std::string bytes = portus::encode_mqtt_connect("phone", "", "", 0) + publish(1, "owntracks/a/phone", kLocation) + publish(1, "owntracks/a/phone", kLocation) + publish(1, "elsewhere/a/phone", kLocation);
	CHECK_EQ(portus::socket_send(phone, bytes.data(), bytes.size()), static_cast<long>(bytes.size()));
	std::string replies;
	char buffer[64];
	while (replies.size() < 16 && portus::wait_socket(phone, portus::kRead, 5000) != 0) {
		const long size = portus::socket_recv(phone, buffer, sizeof buffer);
		if (size <= 0) break;
		replies.append(buffer, static_cast<std::size_t>(size));
	}
	CHECK_EQ(replies.size(), std::size_t{ 16 });
	CHECK_EQ(delivered.load(), 2);
	service.stop();
	CHECK(portus::wait_socket(phone, portus::kRead, 5000) != 0);
	CHECK(portus::socket_recv(phone, buffer, sizeof buffer) <= 0);
	portus::close_socket(phone);
	service.stop();
}
