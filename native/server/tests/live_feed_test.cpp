// Domain: location-and-presence
//イベントループを回した本物の WebSocket で確かめる
#include "locations/live_feed.hpp"

#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <portus/event_loop.hpp>
#include <portus/http.hpp>

#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

//別のスレッドに届いたものを待つ
class Received {
public:
	void add(std::string text) {
		{
			const std::lock_guard lock(mutex_);
			texts_.push_back(std::move(text));
		}
		changed_.notify_all();
	}
	//count 個目が届くまで待つ。届かなければ空
	std::string at(std::size_t index) {
		std::unique_lock lock(mutex_);
		changed_.wait_for(lock, std::chrono::seconds(10), [&] { return texts_.size() > index; });
		return index < texts_.size() ? texts_[index] : "";
	}

private:
	std::mutex mutex_;
	std::condition_variable changed_;
	std::vector<std::string> texts_;
};

struct Server {
	locations::LiveFeed feed;
	portus::LoopThread thread;
	std::unique_ptr<portus::HttpServer> http;
	int port = 0;

	Server() {
		portus::HttpServerOptions options;
		options.websocket_upgrade = feed.upgrade_options();
		thread.loop().dispatch_sync([&] {
			http = std::make_unique<portus::HttpServer>(thread.loop(), std::move(options));
			port = http->listen(0);
		});
	}
	~Server() {
		http->close();
		thread.loop().dispatch_sync([&] { http.reset(); });
	}
};

std::shared_ptr<portus::WebSocket> connect(Server& server, Received& received) {
	std::shared_ptr<portus::WebSocket> client;
	server.thread.loop().dispatch_sync([&] {
		client = portus::connect_websocket(server.thread.loop(), "ws://127.0.0.1:" + std::to_string(server.port) + "/ws/locations");
		client->on_message = [&received](std::string_view text, bool) { received.add(std::string(text)); };
		client->on_ping = [&received](std::string_view) { received.add("ping"); };
		client->on_close = [&received](int code, std::string_view) { received.add("close " + std::to_string(code)); };
	});
	return client;
}

bool wait_for_clients(const locations::LiveFeed& feed, std::size_t count) {
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
	while (feed.client_count() != count && std::chrono::steady_clock::now() < deadline) std::this_thread::sleep_for(std::chrono::milliseconds(5));
	return feed.client_count() == count;
}

}

TEST(live_feed_messages, "位置の配信: 挨拶・新しい点・場所の名前・ping が届き、閉じた相手は忘れる") {
	Server server;
	Received received;
	const auto client = connect(server, received);
	const Json hello = Json::parse(received.at(0));
	CHECK_STR(hello.at("type").as_string(), "hello");
	CHECK(hello.at("ts").is_number());

	locations::Fix fix;
	fix.recorded_at = "2026-03-05T00:00:00.000Z";
	fix.at = { 35.5, 139 };
	fix.velocity_kmh = 3.5;
	server.feed.publish_fix(7, fix);
	CHECK_STR(received.at(1), R"({"type":"location","point":{"id":7,"user_id":"me","device_id":null,"recorded_at":"2026-03-05T00:00:00.000Z","lat":35.5,"lon":139,"accuracy_m":null,"altitude_m":null,"velocity_kmh":3.5,"course_deg":null}})");
	server.feed.publish_place(7, { "東京駅", std::nullopt, "places" });
	CHECK_STR(received.at(2), R"({"type":"location.resolved","id":7,"place_name":"東京駅","place_address":null,"place_source":"places"})");
	server.feed.publish_place(8, {});
	CHECK_STR(received.at(3), R"({"type":"location.resolved","id":8,"place_name":null,"place_address":null,"place_source":"failed"})");
	server.feed.ping();
	CHECK_STR(received.at(4), "ping");

	Received others;
	const auto second = connect(server, others);
	CHECK(!others.at(0).empty());
	CHECK_EQ(server.feed.client_count(), std::size_t{ 2 });
	client->close();
	CHECK(wait_for_clients(server.feed, 1));
	server.feed.ping();
	CHECK_STR(others.at(1), "ping");
	second->terminate();
	CHECK(wait_for_clients(server.feed, 0));
}
