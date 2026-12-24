// Domain: http-api
#include "http/scoped_access.hpp"

#include <map>

#include "test.hpp"

using namespace memoria::server;
using http::Scope;

namespace {

EnvLookup env_of(std::map<std::string, std::string> values) {
	return [values = std::move(values)](const char* name) -> std::optional<std::string> {
		const auto found = values.find(name);
		return found == values.end() ? std::nullopt : std::optional(found->second);
	};
}

const EnvLookup kTokens = env_of({ { "MEMORIA_ADMIN_TOKEN", "fake-admin" }, { "MEMORIA_BOOKMARK_TOKEN", "fake-bookmark" } });

http::RequestOrigin remote(std::optional<std::string> origin = std::nullopt) {
	return { "192.168.1.5", "localhost", std::move(origin), std::nullopt };
}

http::RequestOrigin local(const char* host, std::optional<std::string> origin = std::nullopt) {
	return { "127.0.0.1", host, std::move(origin), std::nullopt };
}

}

TEST(scoped_tokens, "鍵で守る経路: 管理と取り込みの鍵を取り違えても通さない") {
	CHECK(!has_scoped_access(remote(), std::nullopt, Scope::admin, kTokens));
	CHECK(!has_scoped_access(remote(), "", Scope::admin, kTokens));
	CHECK(!has_scoped_access(remote(), "fake-bookmark", Scope::admin, kTokens));
	CHECK(!has_scoped_access(remote(), "fake-admin", Scope::bookmark, kTokens));
	CHECK(has_scoped_access(remote(), "fake-admin", Scope::admin, kTokens));
	CHECK(has_scoped_access(remote("chrome-extension://example"), "fake-bookmark", Scope::bookmark, kTokens));
	CHECK(!has_scoped_access(remote(), "fake-bookmark", Scope::bookmark, env_of({ { "MEMORIA_ADMIN_TOKEN", "fake-admin" } })));
	const EnvLookup same = env_of({ { "MEMORIA_ADMIN_TOKEN", "same" }, { "MEMORIA_BOOKMARK_TOKEN", "same" } });
	CHECK(!has_scoped_access(remote(), "same", Scope::admin, same));
}

TEST(scoped_origin, "鍵で守る経路: 同じ端末でも、名前や出所の偽装は通さない") {
	CHECK(has_scoped_access(local("localhost:5180"), std::nullopt, Scope::admin, kTokens));
	CHECK(!has_scoped_access(local("attacker.example"), std::nullopt, Scope::admin, kTokens));
	CHECK(!has_scoped_access(local("localhost", "null"), "fake-admin", Scope::admin, kTokens));
	CHECK(!has_scoped_access(local("localhost", "https://attacker.example"), "fake-admin", Scope::admin, kTokens));
	//拡張機能は、同じ端末からでも鍵が要る
	CHECK(!has_scoped_access(local("localhost", "chrome-extension://example"), std::nullopt, Scope::bookmark, kTokens));
	//https で受ける中継の向こう。名前が合い、鍵があれば通す
	CHECK(has_scoped_access({ "127.0.0.1", "memoria.example", "https://memoria.example", "https" }, "fake-admin", Scope::admin, kTokens));
}
