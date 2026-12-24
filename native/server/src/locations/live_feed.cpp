// Domain: location-and-presence
#include "locations/live_feed.hpp"

#include <utility>

#include <portus/json.hpp>
#include <portus/util.hpp>

#include "http/machine_names.hpp"
#include "http/same_machine.hpp"

namespace memoria::server::locations {

using portus::Json;

namespace {

constexpr std::size_t kMaxIncomingBytes = 4 * 1024;		//画面からは何も送ってこない

template <class T>
Json or_null(const std::optional<T>& value) {
	return value ? Json(*value) : Json();
}

}

portus::WebSocketUpgradeOptions LiveFeed::upgrade_options() {
	portus::WebSocketUpgradeOptions options;
	options.path = "/ws/locations";
	options.max_payload = kMaxIncomingBytes;
	//ほかの経路と同じ所からだけ受ける
	options.authorize = [](const portus::RequestHead& head, std::string_view remote_address) {
		return http::is_known_source(http::request_origin(head.headers, remote_address), http::current_machine_names()) ? std::optional<Json>(Json()) : std::nullopt;
	};
	options.on_connection = [this](const Client& client, const portus::RequestHead&, const Json&) { add(client); };
	return options;
}

void LiveFeed::add(const Client& client) {
	client->on_close = [this, closed = client.get()](int, std::string_view) { remove(closed); };
	{
		const std::lock_guard lock(mutex_);
		clients_.push_back(client);
	}
	client->send(Json::object({ { "type", "hello" }, { "ts", portus::now_ms() } }).dump());
}

void LiveFeed::remove(const portus::WebSocket* client) {
	const std::lock_guard lock(mutex_);
	std::erase_if(clients_, [client](const Client& known) { return known.get() == client; });
}

std::vector<LiveFeed::Client> LiveFeed::clients() const {
	const std::lock_guard lock(mutex_);
	return clients_;
}

std::size_t LiveFeed::client_count() const {
	const std::lock_guard lock(mutex_);
	return clients_.size();
}

void LiveFeed::release() {
	std::vector<Client> released;
	const std::lock_guard lock(mutex_);
	released.swap(clients_);
}

void LiveFeed::publish(const Json& message) {
	const std::vector<Client> listening = clients();	//送る間に閉じると remove が呼ばれるので、鍵を離してから送る
	if (listening.empty()) return;
	const std::string text = message.dump();
	for (const Client& client : listening) client->send(text);
}

void LiveFeed::publish_fix(std::int64_t id, const Fix& fix) {
	publish(Json::object({ { "type", "location" }, { "point", Json::object({
		{ "id", id }, { "user_id", fix.user_id }, { "device_id", or_null(fix.device_id) }, { "recorded_at", fix.recorded_at },
		{ "lat", fix.at.latitude }, { "lon", fix.at.longitude },
		{ "accuracy_m", or_null(fix.accuracy_m) }, { "altitude_m", or_null(fix.altitude_m) },
		{ "velocity_kmh", or_null(fix.velocity_kmh) }, { "course_deg", or_null(fix.course_deg) },
	}) } }));
}

void LiveFeed::publish_place(std::int64_t id, const ResolvedPlace& place) {
	publish(Json::object({
		{ "type", "location.resolved" }, { "id", id },
		{ "place_name", or_null(place.name) }, { "place_address", or_null(place.address) }, { "place_source", place.source },
	}));
}

void LiveFeed::ping() {
	for (const Client& client : clients()) client->ping();
}

}
