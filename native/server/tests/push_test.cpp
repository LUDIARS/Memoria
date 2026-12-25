// Domain: service-runtime
//応答・届く中身・署名は native/parity/cases/push.mjs で Node 版と比べる。ここは、鍵の置き方と、断られたとき・止まるときの扱い
#include "push/sender.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <filesystem>
#include <latch>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include <lapilli/fs.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/crypto.hpp>

#include "bookmarks/summary_notices.hpp"
#include "canned_server.hpp"
#include "memory_db.hpp"
#include "net/fetch_error.hpp"
#include "net/public_hop.hpp"
#include "push/vapid_keys.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

//web-push の generateVAPIDKeys() で作ったもの
constexpr const char* kNodeFile = "{\n  \"publicKey\": \"BEZI1iUEvLnCmanrU5-KTzW1SE1kVWTeo308pWsVNn7OoFLEGJb-LwzjG6c9XQb1trHfDO6pGLXu2cRnmaQxMqM\",\n  \"privateKey\": \"HJiigdfG5vvsOr7vlYluNMQUuRKkx_RWEQzyeM-hwT4\"\n}";

class TempDir {
public:
	TempDir() : path_(memoria::shared::path_from_utf8(name_.str() + ".d")) { std::filesystem::create_directories(path_); }
	~TempDir() {
		std::error_code ignored;
		std::filesystem::remove_all(path_, ignored);
	}
	TempDir(const TempDir&) = delete;
	TempDir& operator=(const TempDir&) = delete;
	[[nodiscard]] const std::filesystem::path& path() const { return path_; }

private:
	testing::TempPath name_;
	std::filesystem::path path_;
};

EnvLookup env_of(std::map<std::string, std::string> values) {
	return [values = std::move(values)](const char* name) -> std::optional<std::string> {
		const auto found = values.find(name);
		return found == values.end() ? std::nullopt : std::optional(found->second);
	};
}

struct Phone {
	portus::P256KeyPair keys = portus::p256_generate();
	std::string auth = portus::random_bytes(16);
};

void subscribe(db::Database& db, int id, const std::string& endpoint, const std::string& p256dh, const std::string& auth) {
	db.prepare("INSERT INTO push_subscriptions (id, endpoint, p256dh, auth, created_at) VALUES (?, ?, ?, ?, '2026-01-01')").bind_all(id, endpoint, p256dh, auth).run();
}

struct Fixture {
	Phone phone;
	db::SharedDatabase database{ [this] {
		db::Database db = testing_support::memory_db();
		db::ensure_all_schemas(db);
		const std::string key = portus::base64url_encode(phone.keys.public_key);
		const std::string auth = portus::base64url_encode(phone.auth);
		subscribe(db, 1, "https://push.test/ok", key, auth);
		subscribe(db, 2, "https://push.test/gone", key, auth);
		subscribe(db, 3, "https://push.test/busy", key, auth);
		subscribe(db, 4, "https://push.test/bad-key", "AAAA", auth);
		subscribe(db, 5, "https://push.test/bad-auth", key, "AAAA");
		subscribe(db, 6, "https://push.test/down", key, auth);
		return db;
	}() };
	std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
	std::mutex mutex;		//端末へは並べて送る
	std::vector<std::string> asked;

	push::SenderDeps deps() {
		const portus::P256KeyPair own = portus::p256_generate();
		const auto post = [this](const std::string& url, const portus::HeaderList&, const std::string&) {
			const std::string name = url.substr(url.rfind('/') + 1);
			{
				const std::lock_guard lock(mutex);
				asked.push_back(name);
			}
			if (name == "down") throw net::FetchError("だめでした");
			return name == "gone" ? 410 : name == "busy" ? 503 : 201;
		};
		return { database, { "mailto:a@example.test", portus::base64url_encode(own.public_key), portus::base64url_encode(own.private_key) }, post, stop, {} };
	}
};

}

TEST(vapid_file, "VAPID の鍵: 作って置いたものを次の起動で使う。Node 版が作ったファイルも読む") {
	const TempDir dir;
	const portus::VapidKeys made = push::load_or_create_vapid_keys(dir.path(), env_of({}), {});
	CHECK_STR(made.subject, "mailto:noreply@memoria.local");
	const std::string file = lapilli::fs::read_file_or_throw(dir.path() / "vapid.json", 1000);
	CHECK_STR(file, "{\n  \"publicKey\": \"" + made.public_key + "\",\n  \"privateKey\": \"" + made.private_key + "\"\n}");
	const portus::VapidKeys again = push::load_or_create_vapid_keys(dir.path(), env_of({ { "VAPID_SUBJECT", "https://a.test/" }, { "VAPID_PUBLIC_KEY", "片方だけ" } }), {});
	CHECK_STR(again.private_key, made.private_key);
	CHECK_STR(again.subject, "https://a.test/");
	lapilli::fs::write_file(dir.path() / "vapid.json", kNodeFile);
	CHECK_STR(push::load_or_create_vapid_keys(dir.path(), env_of({}), {}).public_key, "BEZI1iUEvLnCmanrU5-KTzW1SE1kVWTeo308pWsVNn7OoFLEGJb-LwzjG6c9XQb1trHfDO6pGLXu2cRnmaQxMqM");
}

TEST(vapid_refusals, "VAPID の鍵: 読めない・形の違うものは、作り直さずに失敗する") {
	const TempDir dir;
	for (const char* content : { "", "{}", "{\"publicKey\":\"AAAA\",\"privateKey\":\"AAAA\"}", "壊れた" }) {
		lapilli::fs::write_file(dir.path() / "vapid.json", content);
		CHECK_THROWS(push::load_or_create_vapid_keys(dir.path(), env_of({}), {}));
		CHECK_STR(lapilli::fs::read_file_or_throw(dir.path() / "vapid.json", 1000), content);
	}
	const portus::P256KeyPair pair = portus::p256_generate();
	std::map<std::string, std::string> env = { { "VAPID_PUBLIC_KEY", portus::base64url_encode(pair.public_key) }, { "VAPID_PRIVATE_KEY", portus::base64url_encode(pair.private_key) } };
	CHECK_STR(push::load_or_create_vapid_keys(dir.path(), env_of(env), {}).public_key, env["VAPID_PUBLIC_KEY"]);
	env["VAPID_SUBJECT"] = "http://a.test/";
	CHECK_THROWS(push::load_or_create_vapid_keys(dir.path(), env_of(env), {}));
}

TEST(push_results, "送る: 届かなくなった購読だけを止め、ほかの失敗は残して続ける") {
	Fixture fixture;
	const push::Sender sender(fixture.deps());
	const Json result = sender.send_to_all(Json::object({ { "title", "x" } }));
	CHECK_STR(result.dump(), R"({"sent":1,"revoked":1,"errors":[{"id":3,"status":503,"message":"Received unexpected response code"},)"
		R"({"id":4,"status":0,"message":"The subscription p256dh value should be 65 bytes long."},{"id":5,"status":0,"message":"The subscription auth key should be at least 16 bytes long"},)"
		R"({"id":6,"status":0,"message":"だめでした"}]})");
	fixture.asked.clear();
	CHECK_EQ(sender.send_to_all(Json::object()).at("revoked").as_number(), 0.0);
	std::ranges::sort(fixture.asked);
	CHECK_EQ(fixture.asked, (std::vector<std::string>{ "busy", "down", "ok" }));
}

TEST(push_parallel, "送る: 端末へ並べて送る。答えの遅い端末を、ほかの端末が待たない") {
	Fixture fixture;
	push::SenderDeps deps = fixture.deps();
	std::latch all_asked(4);		//鍵の形の正しい 4 台。1 台ずつ送ると、最初の 1 台で止まる
	deps.post = [&](const std::string&, const portus::HeaderList&, const std::string&) {
		all_asked.arrive_and_wait();
		return 201;
	};
	CHECK_EQ(push::Sender(std::move(deps)).send_to_all(Json::object()).at("sent").as_number(), 4.0);
}

TEST(push_stops, "送る: 終わる合図の後は、残りの端末へ送らない") {
	Fixture fixture;
	push::Sender sender(fixture.deps());
	*fixture.stop = true;
	CHECK_THROWS(sender.send_to_all(Json::object()));
	sender.notify({ "題", "本文", "印", "/" });		//投げない
	CHECK(fixture.asked.empty());
}

TEST(push_private_address, "送る: 公開でないアドレスと、https でない相手には送らない") {
	const push::Post post = push::push_service(env_of({}), nullptr);
	for (const char* url : { "https://127.0.0.1/x", "https://[::1]/x", "https://10.0.0.1/x" }) {
		bool is_blocked = false;
		try {
			(void)post(url, {}, "x");
		} catch (const net::BlockedUrlError&) {
			is_blocked = true;
		}
		CHECK(is_blocked);
	}
	CHECK_THROWS(post("http://push.test/x", {}, "x"));
	CHECK_THROWS(post("push.test", {}, "x"));
}

TEST(public_post, "公開の相手への POST: 本文の長さを書き、状態だけを返す") {
	testing_support::CannedServer server({ "HTTP/1.1 201 Created\r\nContent-Length: 3\r\n\r\nabc" });
	net::PublicNetwork network;
	network.lookup = [](const std::string&) { return std::vector{ *net::parse_ip_address("203.0.113.5") }; };
	network.connect = [&](const net::IpAddress&, int, const net::Patience& patience) { return net::connect_to(*net::parse_ip_address("127.0.0.1"), server.port(), patience); };
	const int status = net::post_public_hop(*net::parse_web_url("http://push.test/a?b"), { { "TTL", "5" }, { "Host", "x" } }, "body", net::Patience(std::chrono::seconds(5), nullptr), network);
	CHECK_EQ(status, 201);
	CHECK(server.requests().at(0).starts_with("POST /a?b HTTP/1.1\r\nTTL: 5\r\nAccept-Encoding: identity\r\nHost: push.test\r\nConnection: close\r\nContent-Length: 4\r\n\r\n"));
}

TEST(summary_batches, "要約の知らせ: 5 件溜まるか、少し待つと、まとめて 1 つにする") {
	std::mutex mutex;
	std::condition_variable changed;
	std::vector<push::Notice> notices;
	const auto keep = [&](const push::Notice& notice) {
		const std::lock_guard lock(mutex);
		notices.push_back(notice);
		changed.notify_all();
	};
	const auto wait_for = [&](std::size_t count) {
		std::unique_lock lock(mutex);
		return changed.wait_for(lock, std::chrono::seconds(10), [&] { return notices.size() >= count; });
	};
	bookmarks::SummaryNotices slow(keep, {});
	for (const char* title : { "a", "", "c", "d" }) slow.add(title);
	CHECK(notices.empty());
	slow.add(std::string(59, 'x') + "😀");
	CHECK(wait_for(1));
	CHECK_STR(notices[0].title, "📚 AI 要約完了 (5 件)");
	CHECK_STR(notices[0].body, "・a\n・(untitled)\n・c\n・d\n・" + std::string(59, 'x'));
	CHECK_STR(notices[0].tag + notices[0].url, "memoria-bookmark-summary/?tab=bookmarks");

	bookmarks::SummaryNotices quick(keep, {}, std::chrono::milliseconds(20));
	quick.add("一つ");
	CHECK(wait_for(2));
	quick.add("次");
	CHECK(wait_for(3));
	CHECK_STR(notices[1].title + notices[2].body, "📚 AI 要約完了 (1 件)・次");
}
