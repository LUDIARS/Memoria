// Domain: location-and-presence
#pragma once
//新しい位置を画面へ流す WebSocket (/ws/locations。server/lib/ws-locations.ts)
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <portus/http_websocket.hpp>

#include "locations/fix.hpp"

namespace memoria::server::locations {

//場所の名前が分かった (または分からなかった) 知らせ
struct ResolvedPlace {
	std::optional<std::string> name;
	std::optional<std::string> address;
	std::string source = "failed";		//"places" / "geocode" / "cached" / "failed"
};

//HTTP サーバより後に破棄する (繋がっている相手がこれを参照する)
//Thread-safety: thread-safe
class LiveFeed {
public:
	LiveFeed() = default;
	LiveFeed(const LiveFeed&) = delete;
	LiveFeed& operator=(const LiveFeed&) = delete;

	[[nodiscard]] portus::WebSocketUpgradeOptions upgrade_options();

	void publish_fix(std::int64_t id, const Fix& fix);
	void publish_place(std::int64_t id, const ResolvedPlace& place);
	//黙っている接続を、間の中継 (Cloudflare は 100 秒ほど) に切られないようにする
	void ping();
	[[nodiscard]] std::size_t client_count() const;
	//本体が終わるとき、イベントループより先に接続を手放す
	void release();

private:
	using Client = std::shared_ptr<portus::WebSocket>;

	void add(const Client& client);
	void remove(const portus::WebSocket* client);
	[[nodiscard]] std::vector<Client> clients() const;
	void publish(const portus::Json& message);

	mutable std::mutex mutex_;
	std::vector<Client> clients_;
};

}
