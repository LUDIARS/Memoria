// Domain: discord-integration
//Discord とのつなぎ方。届く要求の全体は native/parity/cases/discord-gateway.mjs で Node 版と比べる。ここは、やりとりの決まりと、止め方・諦め方・守り
#include "discord/gateway.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <portus/event_loop.hpp>
#include <portus/ws.hpp>

#include "canned_server.hpp"
#include "discord/rest.hpp"
#include "test.hpp"

using namespace memoria::server;
using discord::GatewayProtocol;
using discord::Recovery;
using portus::Json;

namespace {

constexpr const char* kHello = R"({"op":10,"d":{"heartbeat_interval":45000}})";
constexpr const char* kReady = R"({"op":0,"t":"READY","s":1,"d":{"session_id":"one","resume_gateway_url":"wss://resume.test/"}})";

GatewayProtocol logged_in() {
	GatewayProtocol protocol("dummy");
	(void)protocol.receive(kHello);
	(void)protocol.receive(kReady);
	return protocol;
}

//偽の Gateway。つながるたびに HELLO を送り、届いた文を覚える
class FakeGateway {
public:
	FakeGateway() : server_(std::make_unique<portus::WebSocketServer>(loop_.loop())) {
		server_->on_connection = [this](const std::shared_ptr<portus::WebSocket>& socket, const portus::RequestHead& request) {
			socket->on_message = [this](std::string_view text, bool) { add(std::string(text)); };
			socket->on_close = [this](int code, std::string_view) { add("closed " + std::to_string(code)); };
			add("connected " + request.target);
			socket_ = socket;
			socket->send(kHello);
		};
		loop_.loop().dispatch_sync([this] { port_ = server_->listen(0); });
	}
	~FakeGateway() {
		loop_.loop().dispatch_sync([this] {
			server_->close();
			server_.reset();
			socket_.reset();
		});
	}
	FakeGateway(const FakeGateway&) = delete;
	FakeGateway& operator=(const FakeGateway&) = delete;

	[[nodiscard]] std::string url() const { return "ws://127.0.0.1:" + std::to_string(port_); }
	void send(std::string text) {
		loop_.loop().dispatch_sync([&] { socket_->send(text); });
	}
	void disconnect(int code) {
		loop_.loop().dispatch_sync([&] { socket_->close(code); });
	}
	//始まりが prefix の文が、次に届くまで待つ
	std::string next(const std::string& prefix) {
		std::unique_lock lock(mutex_);
		std::string found;
		changed_.wait_for(lock, std::chrono::seconds(10), [&] {
			while (read_ < texts_.size()) {
				if (std::string text = texts_[read_++]; text.starts_with(prefix)) {
					found = std::move(text);
					return true;
				}
			}
			return false;
		});
		return found;
	}
	std::size_t count(const std::string& prefix) {
		const std::lock_guard lock(mutex_);
		return static_cast<std::size_t>(std::ranges::count_if(texts_, [&](const std::string& text) { return text.starts_with(prefix); }));
	}

private:
	void add(std::string text) {
		{
			const std::lock_guard lock(mutex_);
			texts_.push_back(std::move(text));
		}
		changed_.notify_all();
	}

	std::mutex mutex_;
	std::condition_variable changed_;
	std::vector<std::string> texts_;
	std::size_t read_ = 0;
	std::shared_ptr<portus::WebSocket> socket_;
	int port_ = 0;
	portus::LoopThread loop_;
	std::unique_ptr<portus::WebSocketServer> server_;
};

constexpr discord::GatewayPace kFast{
	.first_retry = std::chrono::milliseconds(5), .longest_retry = std::chrono::milliseconds(20), .between_identifies = std::chrono::milliseconds(1), .establishing = std::chrono::seconds(20),
};

std::string ready_at(const FakeGateway& server) {
	return R"({"op":0,"t":"READY","s":7,"d":{"session_id":"one","resume_gateway_url":")" + server.url() + R"("}})";
}

std::string http_response(const std::string& status, const std::string& headers, const std::string& body) {
	return "HTTP/1.1 " + status + "\r\n" + headers + "Content-Length: " + std::to_string(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
}

}

TEST(discord_protocol_identify, "Discord: 始めて名乗り、READY のあとは心拍に続きの番号を載せる") {
	GatewayProtocol protocol("dummy");
	const auto hello = protocol.receive(kHello);
	CHECK_EQ(hello.heartbeat_interval_ms.value_or(0), 45'000);
	const Json identify = Json::parse(hello.replies.at(0));
	CHECK_EQ(identify.at("op").as_number(), 2);
	CHECK_STR(identify.at("d").at("token").as_string(), "dummy");
	CHECK_EQ(identify.at("d").at("intents").as_number(), 38787);
	CHECK_STR(protocol.heartbeat_due().replies.at(0), R"({"op":1,"d":null})");
	(void)protocol.receive(R"({"op":11})");
	CHECK_STR(protocol.receive(kReady).event->type, "READY");
	(void)protocol.receive(R"({"op":0,"t":"MESSAGE_CREATE","s":5,"d":{}})");
	(void)protocol.receive(R"({"op":0,"t":"MESSAGE_CREATE","s":3,"d":{}})");
	CHECK_STR(protocol.heartbeat_due().replies.at(0), R"({"op":1,"d":5})");
	CHECK_STR(protocol.receive(R"({"op":1})").replies.at(0), R"({"op":1,"d":5})");
}

TEST(discord_protocol_recovery, "Discord: 切れ方で、続きからか始めからかを決める") {
	const auto after = [](const char* text) {
		GatewayProtocol protocol = logged_in();
		return protocol.receive(text).recovery;
	};
	CHECK(after(R"({"op":7})") == Recovery::resume);
	CHECK(after(R"({"op":9,"d":false})") == Recovery::identify);
	CHECK(after(R"({"op":9,"d":true})") == Recovery::none);
	for (const char* odd : { "", "{", "null", "5", "[]", "{}", R"({"op":"x"})", R"({"op":1e300})", R"({"op":-1})", R"({"op":0,"t":5,"s":1e300,"d":null})" }) CHECK(after(odd) == Recovery::none);

	const auto closed = [](int code) {
		GatewayProtocol protocol = logged_in();
		return protocol.closed(code);
	};
	for (const int code : { 1001, 1006, 4000, 4001, 4002, 4009 }) CHECK(closed(code) == Recovery::resume);
	for (const int code : { 1000, 4003, 4005, 4007, 4008 }) CHECK(closed(code) == Recovery::identify);
	for (const int code : { 4004, 4010, 4011, 4012, 4013, 4014 }) CHECK(closed(code) == Recovery::give_up);
	CHECK(GatewayProtocol("dummy").closed(1006) == Recovery::identify);

	GatewayProtocol quiet = logged_in();
	CHECK_EQ(quiet.heartbeat_due().replies.size(), 1U);
	CHECK(quiet.heartbeat_due().recovery == Recovery::resume);		//返事が無いまま、次の心拍の時刻
	quiet.connected();
	const Json resume = Json::parse(quiet.receive(kHello).replies.at(0));
	CHECK_EQ(resume.at("op").as_number(), 6);
	CHECK_STR(resume.at("d").at("session_id").as_string(), "one");
}

TEST(discord_gateway_reconnects, "Discord: 切れたら続きから、token が違えば諦める") {
	FakeGateway server;
	std::atomic<int> events{ 0 };
	std::atomic<int> asked{ 0 };
	discord::Gateway gateway({
		.token = "dummy", .find_url = [&] { ++asked; return std::optional(server.url()); }, .on_event = [&](discord::GatewayEvent) { ++events; }, .allows_plain_text = true, .log = {}, .pace = kFast,
	});
	gateway.start();
	CHECK_STR(server.next("connected"), "connected /?v=10&encoding=json");
	CHECK(!server.next(R"({"op":2)").empty());
	server.send(ready_at(server));
	server.send(R"({"op":7})");
	CHECK_STR(server.next("closed"), "closed 4200");
	CHECK_STR(server.next(R"({"op":6)"), R"({"op":6,"d":{"token":"dummy","seq":7,"session_id":"one"}})");
	server.send(R"({"op":0,"t":"RESUMED","s":8,"d":{}})");
	server.disconnect(4004);
	CHECK_STR(server.next("closed"), "closed 4004");
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	CHECK_EQ(server.count("connected"), 2U);
	CHECK_EQ(events.load(), 2);
	CHECK_EQ(asked.load(), 1);
	gateway.stop();
}

TEST(discord_gateway_stops, "Discord: 止めるときは、ふつうに閉じてすぐ終わる。行き先が分からない間も止まる") {
	FakeGateway server;
	discord::Gateway connected({ .token = "dummy", .find_url = [&] { return std::optional(server.url()); }, .on_event = [](discord::GatewayEvent) {}, .allows_plain_text = true, .log = {} });
	connected.start();
	CHECK(!server.next(R"({"op":2)").empty());
	server.send(ready_at(server));
	const auto started = std::chrono::steady_clock::now();
	connected.stop();
	CHECK_STR(server.next("closed"), "closed 1000");

	discord::Gateway lost({ .token = "dummy", .find_url = []() -> std::optional<std::string> { throw std::runtime_error("no way"); }, .on_event = [](discord::GatewayEvent) {}, .log = {} });
	lost.start();
	std::this_thread::sleep_for(std::chrono::milliseconds(20));
	lost.stop();
	CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(4));
}

TEST(discord_gateway_plain, "Discord: 暗号化されていない行き先へは、token を送らない") {
	FakeGateway server;
	std::atomic<int> asked{ 0 };
	discord::Gateway gateway({ .token = "dummy", .find_url = [&] { ++asked; return std::optional(server.url()); }, .on_event = [](discord::GatewayEvent) {}, .log = {}, .pace = kFast });
	gateway.start();
	while (asked < 3) std::this_thread::sleep_for(std::chrono::milliseconds(5));
	gateway.stop();
	CHECK_EQ(server.count("connected"), 0U);
}

TEST(discord_rest_refused, "Discord: token が断られたら、そのあとは送らない。失敗の文に番地は入らない") {
	testing_support::CannedServer server({ http_response("401 Unauthorized", "", R"({"code":0,"message":"401: Unauthorized"})"), http_response("200 OK", "", "{}") });
	discord::Rest rest({ .base = "http://127.0.0.1:" + std::to_string(server.port()), .token = "dummy", .stop = nullptr, .log = {} });
	const discord::Call call{ .method = "GET", .path = "/secret-path", .bucket = "x" };
	for (int i = 0; i < 2; ++i) {
		try {
			(void)rest.call(call);
			CHECK(false);
		} catch (const discord::RestError& error) {
			CHECK_EQ(error.status(), 401);
			CHECK_STR(error.what(), "Discord answered 401");
		}
	}
	CHECK_EQ(server.requests().size(), 1U);
}

TEST(discord_rest_limits, "Discord: 使い切ったら、ほかの宛先は止めずに待つ。待つ間も止められる") {
	const std::string used_up = "X-RateLimit-Remaining: 0\r\nX-RateLimit-Reset-After: 30\r\n";
	testing_support::CannedServer server({ http_response("200 OK", used_up, R"({"id":"1"})"), http_response("200 OK", "", "") });
	const auto stop = std::make_shared<std::atomic<bool>>(false);
	discord::Rest rest({ .base = "http://127.0.0.1:" + std::to_string(server.port()), .token = "dummy", .stop = stop, .log = {} });
	CHECK_STR(rest.call({ .method = "POST", .path = "/a", .bucket = "a", .body = Json::object() }).at("id").as_string(), "1");
	CHECK(rest.call({ .method = "POST", .path = "/b", .bucket = "b", .is_signed = false }).is_null());
	std::thread stopper([&] {
		std::this_thread::sleep_for(std::chrono::milliseconds(50));
		*stop = true;
	});
	bool is_stopped = false;
	try {
		(void)rest.call({ .method = "POST", .path = "/a", .bucket = "a" });
	} catch (const runtime::Stopped&) {
		is_stopped = true;
	}
	stopper.join();
	CHECK(is_stopped);
	const std::vector<std::string> requests = server.requests();
	CHECK_EQ(requests.size(), 2U);
	CHECK(requests.at(0).find("Authorization: Bot dummy") != std::string::npos);
	CHECK(requests.at(1).find("Authorization") == std::string::npos);
}
