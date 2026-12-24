// Domain: http-api
#include "http/same_machine.hpp"

#include <optional>
#include <string>
#include <utility>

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

namespace {

constexpr const char* kExtension = "chrome-extension://abcdefghijklmnopabcdefghijklmnop";

//Tailscale にも入っている端末
const MachineNames kOnTailnet = { "study-pc", { "127.0.0.1", "192.168.0.10", "100.101.2.3", "fd7a:115c:a1e0::5" } };

RequestOrigin sent_by_page(const char* site, const char* mode, std::optional<std::string> origin = std::nullopt) {
	RequestOrigin request = from("127.0.0.1", "localhost:5180");
	request.origin = std::move(origin);
	request.fetch_site = site;
	request.fetch_mode = mode;
	return request;
}

}

TEST(known_source_tailscale, "知っている所: 同じ Tailscale の端末は、アドレスでも名前でも通す") {
	for (const char* host : { "100.101.2.3:5180", "study-pc:5180", "study-pc.tail1234.ts.net", "renamed.tail1234.ts.net:443", "[fd7a:115c:a1e0::5]:5180" }) {
		CHECK(is_known_source(from("100.64.0.1", host), kOnTailnet));
		CHECK(is_known_source(from("fd7a:115c:a1e0::9", host), kOnTailnet));
	}
	//tailscale serve を通ると、同じ端末から *.ts.net の名前で来る
	CHECK(is_known_source({ "127.0.0.1", "study-pc.tail1234.ts.net", "https://study-pc.tail1234.ts.net", "https" }, kOnTailnet));
	CHECK(!is_same_machine(from("100.64.0.1", "100.101.2.3:5180"), kOnTailnet));		//全部の画面と設定は、これまでどおり同じ端末だけ
}

TEST(known_address, "知っている所: アドレスだけで見る受け口 (MQTT) も、同じ端末と Tailscale だけ") {
	for (const char* remote : { "127.0.0.1", "::ffff:100.64.0.1", "fd7a:115c:a1e0::9", "192.168.0.10" }) CHECK(is_known_address(remote, kOnTailnet));
	for (const char* remote : { "192.168.0.11", "203.0.113.5", "" }) CHECK(!is_known_address(remote, kOnTailnet));
}

TEST(known_source_others, "知っている所: LAN やよその端末と、よその名前では通さない") {
	for (const char* remote : { "192.168.0.11", "100.63.255.255", "100.128.0.1", "203.0.113.5", "fd7a:115c:a1e1::1", "100.64.0.1.evil", "" }) {
		CHECK(!is_known_source(from(remote, "192.168.0.10:5180"), kOnTailnet));
	}
	for (const char* host : { "evil.example", "ts.net", ".ts.net", "evil-ts.net", "study-pc.ts.net.evil.example", "" }) {
		CHECK(!is_known_source(from("127.0.0.1", host), kOnTailnet));
	}
	CHECK(!is_known_source(from("100.64.0.1", "192.168.0.10:5180"), kMachine));		//この端末が Tailscale に入っていなければ、範囲だけでは信じない
	CHECK(is_known_source(from("127.0.0.1", "memoria.ai-run-do.com"), kMachine));
}

TEST(known_source_pages, "知っている所: よそのページが起こした要求は、画面を開くほかは通さない") {
	CHECK(!is_known_source(sent_by_page("cross-site", "no-cors"), kMachine));		//Origin の付かない読み込み
	CHECK(!is_known_source(sent_by_page("same-site", "no-cors"), kMachine));		//同じ端末の、別の番号で動くページ
	CHECK(!is_known_source(sent_by_page("cross-site", "cors", "https://evil.example"), kMachine));
	CHECK(!is_known_source(sent_by_page("", "", "http://localhost:3000"), kMachine));
	CHECK(!is_known_source(sent_by_page("cross-site", "navigate", "null"), kMachine));		//よそのページからのフォームの送信
	CHECK(is_known_source(sent_by_page("cross-site", "navigate"), kMachine));
	CHECK(is_known_source(sent_by_page("same-origin", "cors", "http://localhost:5180"), kMachine));
	CHECK(is_known_source(sent_by_page("none", "navigate"), kMachine));
}

TEST(known_source_extension, "知っている所: 拡張機能は、この端末のブラウザから直接のときだけ通す") {
	CHECK(is_known_source(sent_by_page("none", "cors", kExtension), kMachine));
	CHECK(is_known_source(sent_by_page("cross-site", "cors", kExtension), kMachine));
	CHECK_STR(extension_origin(sent_by_page("none", "cors", kExtension)).value_or(""), kExtension);
	CHECK(!is_known_source({ "127.0.0.1", "memoria.ai-run-do.com", kExtension, std::nullopt }, kMachine));
	CHECK(!is_known_source({ "100.64.0.1", "localhost:5180", kExtension, std::nullopt }, kOnTailnet));
	CHECK(!extension_origin(sent_by_page("none", "cors", "https://evil.example")));
	CHECK(!extension_origin(sent_by_page("none", "cors")));
}
