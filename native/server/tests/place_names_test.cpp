// Domain: location-and-presence
#include "place_names/resolver.hpp"

#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>

#include "runtime/stop.hpp"

#include "canned_server.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

std::string answer(const std::string& json) {
	return "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(json.size()) + "\r\n\r\n" + json;
}

//偽の Google と、点を 1 つずつ足せる DB
class World {
public:
	explicit World(std::vector<std::string> replies) : server_(std::move(replies)), database_(make_db()), resolver_(deps()) {}

	std::int64_t add(double latitude) {
		return database_.with([&](db::Database& db) {
			return db.prepare("INSERT INTO gps_locations (recorded_at, lat, lon) VALUES (?, ?, 139)").bind_all("t" + std::to_string(latitude), latitude).run().last_insert_rowid;
		});
	}
	std::string column(const char* name, std::int64_t id) {
		return database_.with([&](db::Database& db) { return testing_support::scalar_text(db, "SELECT COALESCE(" + std::string(name) + ", '-') FROM gps_locations WHERE id = " + std::to_string(id)); });
	}
	void wait_published(std::size_t count) {
		while (published() < count) std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
	std::size_t published() {
		const std::lock_guard lock(mutex_);
		return published_.size();
	}

	testing_support::CannedServer server_;
	std::shared_ptr<std::atomic<bool>> stop_ = std::make_shared<std::atomic<bool>>(false);
	db::SharedDatabase database_;
	std::mutex mutex_;
	std::map<std::int64_t, place_names::Resolution> published_;
	place_names::Resolver resolver_;

private:
	static db::Database make_db() {
		db::Database db = testing_support::memory_db();
		db::ensure_all_schemas(db);
		db.exec("INSERT INTO app_settings (key, value) VALUES ('maps.api_key', 'secret-key')");
		return db;
	}
	place_names::ResolverDeps deps() {
		const std::string base = "http://127.0.0.1:" + std::to_string(server_.port());
		const auto publish = [this](std::int64_t id, const place_names::Resolution& resolution) {
			const std::lock_guard lock(mutex_);
			published_[id] = resolution;
		};
		return { database_, [base](const char*) { return std::optional(base); }, stop_, publish, portus::Logger{} };
	}
};

}

TEST(place_names_order, "場所の名前: 施設 → 住所の順に聞き、すぐ隣の点は聞かずに使い回す") {
	World world({ answer(R"({"places":[{"displayName":{"text":"駅"},"shortFormattedAddress":"千代田区"}]})"), answer("{}"), answer(R"({"status":"OK","results":[{"formatted_address":"日本、 〒100 東京都"}]})") });
	const std::int64_t first = world.add(35);
	const std::int64_t beside = world.add(35.00001);
	const std::int64_t far_away = world.add(36);
	for (const auto& [id, latitude] : { std::pair(first, 35.0), std::pair(beside, 35.00001), std::pair(far_away, 36.0), std::pair(first, 35.0) }) world.resolver_.resolve_in_background({ id, { latitude, 139 } });
	world.wait_published(3);
	CHECK_STR(world.column("place_name || place_address || place_source", first), "駅千代田区places");
	CHECK_STR(world.column("place_name || place_address || place_source", beside), "駅千代田区cached");
	CHECK_STR(world.column("place_address || place_source", far_away), "〒100 東京都geocode");
	CHECK_EQ(world.server_.requests().size(), 3u);
	CHECK(world.server_.requests()[0].find("X-Goog-Api-Key: secret-key") != std::string::npos);
	CHECK(world.server_.requests()[2].find("GET /maps/api/geocode/json?latlng=36,139&language=ja&result_type=") == 0);
}

TEST(place_names_errors, "場所の名前: 失敗は新しい 20 件だけが、鍵を伏せて残る") {
	World world(std::vector<std::string>(24, "HTTP/1.1 403 X\r\nContent-Length: 2\r\n\r\nno"));
	for (int i = 0; i < 8; ++i) world.add(i);
	CHECK_EQ(world.resolver_.resolve_each(world.resolver_.unresolved_fixes(100), 0, {}), std::size_t{ 8 });
	const Json errors = world.resolver_.recent_errors().at("recent_errors");
	CHECK_EQ(errors.items().size(), 20u);
	CHECK(errors.dump().find("secret") == std::string::npos);
	CHECK(errors.items()[0].at("url").as_string().ends_with("&language=ja&key=***"));
	CHECK_STR(errors.items()[0].at("statusText").as_string(), "Forbidden");
}

TEST(place_names_stop, "場所の名前: 本体が終わるときに途中だった点は、調べていないまま残る") {
	World world({ "" });
	const std::int64_t id = world.add(1);
	world.resolver_.resolve_in_background({ id, { 1, 139 } });
	world.resolver_.resolve_in_background({ id, { 1, 139 } });
	while (world.server_.requests().empty()) std::this_thread::sleep_for(std::chrono::milliseconds(2));
	*world.stop_ = true;
	world.resolver_.stop();
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	CHECK_EQ(world.published(), 0u);
	CHECK_STR(world.column("place_resolved_at", id), "-");
}
