#include "http/same_machine.hpp"

#include "test.hpp"

using namespace memoria::server::http;

namespace {

const MachineNames kMachine = { "study-pc.home", { "127.0.0.1", "192.168.0.10", "fe80::1" } };

RequestOrigin from(const char* remote, const char* host) {
	return { remote, host, std::nullopt, std::nullopt };
}

}

TEST(same_machine_names, "同じ端末: 自分の名前とアドレスだけを通す") {
	for (const char* host : { "localhost:5180", "127.0.0.9", "[::1]:5180", "study-pc.home:5180", "STUDY-PC", "192.168.0.10:5180", "memoria.ai-run-do.com" }) {
		CHECK(is_same_machine(from("::ffff:127.0.0.1", host), kMachine));
	}
	for (const char* host : { "evil.example", "192.168.0.11:5180", "study-pc.evil.example", "127.0.0.1.evil.example", "" }) {
		CHECK(!is_same_machine(from("127.0.0.1", host), kMachine));
	}
}

TEST(same_machine_remote, "同じ端末: 別の端末からは、名前が合っていても通さない") {
	CHECK(is_same_machine(from("192.168.0.10", "192.168.0.10:5180"), kMachine));
	CHECK(is_same_machine(from("fe80::1%eth0", "study-pc"), kMachine));
	CHECK(!is_same_machine(from("192.168.0.11", "192.168.0.10:5180"), kMachine));
	CHECK(!is_same_machine(from("", "localhost"), kMachine));
}

TEST(direct_loopback, "直接の loopback: 公開用の名前と中継の見出しは信じない") {
	CHECK(is_direct_loopback(from("127.0.0.1", "localhost:5180")));
	CHECK(!is_direct_loopback(from("127.0.0.1", "memoria.ai-run-do.com")));
	CHECK(!is_direct_loopback(from("192.168.0.10", "localhost:5180")));
	CHECK(!is_direct_loopback({ "127.0.0.1", "localhost", "https://localhost", "https" }));
	CHECK(is_direct_loopback({ "127.0.0.1", "localhost:5180", "http://localhost:5180", std::nullopt }));
}
