// Domain: service-runtime
//端末への知らせを、チェーンで頼んだとき。今の口は native/parity/cases/push.mjs で Node 版と比べる
#include "chain_bench.hpp"
#include "net/fetch_error.hpp"
#include "notifications/routes.hpp"
#include "push/routes.hpp"
#include "test.hpp"

#include <portus/crypto.hpp>

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

struct Desk : ChainBench {
	Desk() : ChainBench({}, {}) {
		const std::string key = portus::base64url_encode(phone.public_key);
		const std::string auth = portus::base64url_encode(portus::random_bytes(16));
		int id = 0;
		for (const char* name : { "ok", "gone", "busy", "down" }) subscribe(++id, name, key, auth);
		subscribe(++id, "bad-key", "AAAA", auth);
		http::Routes routes = push::routes(database, sender, chains);
		http::append(routes, notifications::routes([this](const Json& payload, chains::Step* step) { return step ? sender.send_to_all(payload, *step) : sender.send_to_all(payload); }, chains));
		serve(std::move(routes));
	}

	void subscribe(int id, const std::string& name, const std::string& key, const std::string& auth) {
		database.with([&](db::Database& db) {
			db.prepare("INSERT INTO push_subscriptions (id, endpoint, p256dh, auth, created_at) VALUES (?, ?, ?, ?, '2026-01-01')").bind_all(id, "https://push.test/" + name, key, auth).run();
		});
	}

	int post(const std::string& url) {
		const std::string name = url.substr(url.rfind('/') + 1);
		if (name == "ok") ++delivered;
		while (is_holding && !*stop) std::this_thread::sleep_for(std::chrono::milliseconds(2));
		if (name == "down") throw net::FetchError("だめでした");
		return name == "gone" ? 410 : name == "busy" ? 503 : 201;
	}

	portus::P256KeyPair phone = portus::p256_generate();
	portus::P256KeyPair own = portus::p256_generate();
	std::atomic<int> delivered = 0;
	std::atomic<bool> is_holding = false;
	push::Sender sender{ {
		database, { "mailto:a@example.test", portus::base64url_encode(own.public_key), portus::base64url_encode(own.private_key) },
		[this](const std::string& url, const portus::HeaderList&, const std::string&) { return post(url); }, stop, {},
	} };
};

std::string refusal(const portus::Reply& reply) {
	return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
}

std::string outcome_of(const Json& envelope, const std::string& key) {
	for (const Json& unit : envelope.at("trace").items()) {
		if (unit.at("key").as_string() == key) return unit.at("status").as_string() + " " + unit.at("error").at("kind").as_string();
	}
	return "";
}

}

TEST(notification_chain, "知らせのチェーン: 端末ごとの結果が届き、どれが失敗しても全体は済む。送り直しても端末へは一度だけ送る") {
	Desk desk;
	CHECK_STR(refusal(desk.begin("/api/notifications", R"(,"title":"終わった")")), "400 MEMORIA_INVALID_ARGUMENT");
	const std::string notice = R"(,"title":"終わった","source":"actio","event":"task.completed")";
	for (int i = 0; i < 2; ++i) CHECK_EQ(desk.begin("/api/notifications", notice).status, 200);
	const Json envelope = desk.finish();
	(void)desk.begin("/api/notifications", notice);
	CHECK_EQ(desk.delivered.load(), 1);
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_EQ(envelope.at("data").at("sent").as_number(), 1.0);
	CHECK_EQ(envelope.at("data").at("revoked").as_number(), 1.0);
	CHECK_EQ(envelope.at("data").at("errors").items().size(), std::size_t{ 3 });
	CHECK_STR(outcome_of(envelope, "1"), "succeeded ");
	CHECK_STR(outcome_of(envelope, "2"), "failed revoked");
	CHECK_STR(outcome_of(envelope, "3"), "failed refused");
	CHECK_STR(outcome_of(envelope, "4"), "failed unreachable");
	CHECK_STR(outcome_of(envelope, "5"), "failed invalid-subscription");
	CHECK_STR(desk.text("SELECT group_concat(id) FROM push_subscriptions WHERE revoked_at IS NOT NULL"), "2");
}

TEST(push_test_chain, "知らせのチェーン: 試しの通知は一つずつ。前のものが終わるまで、次は断る") {
	Desk desk;
	desk.is_holding = true;
	(void)desk.begin("/api/push/test");
	const std::string other = R"({"ctx":{"chain":"22222222-2222-4222-8222-222222222222","call":"1","unitLimit":256}})";
	CHECK_STR(refusal(desk.call("POST", "/api/push/test", other)), "429 CHAIN_BUSY");
	desk.is_holding = false;
	CHECK_EQ(desk.finish().at("data").at("sent").as_number(), 1.0);
}
