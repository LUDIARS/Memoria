// Domain: plugin-framework
//window.memoria の依頼と返事
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "page_bridge.hpp"
#include "test.hpp"

using namespace memoria::desktop;
using memoria::server::wifi::Wifi;

namespace {

struct Desk {
	bool is_auto = false;
	bool is_broken = false;
	std::vector<std::string> log;
	std::optional<Wifi> wifi;

	std::string ask(const std::string& json) {
		const std::optional<BridgeRequest> request = read_bridge_request(json);
		if (!request) return "(refused)";
		std::string answer = "(no reply)";
		const BridgeActions actions{
			.auto_launch = [this] { return is_auto; },
			.set_auto_launch = [this](bool enabled) {
				if (is_broken) throw std::runtime_error("書けません");
				is_auto = enabled;
			},
			.server_port = [] { return 5199; },
			.hide = [this] { log.emplace_back("hide"); },
			.quit = [this] { log.emplace_back("quit"); },
			.find_wifi = [this](const BridgeActions::WifiFound& found) { found(wifi); },
		};
		answer_bridge_request(*request, actions, [&](std::string text) { answer = std::move(text); });
		return answer;
	}
};

}

TEST(desktop_bridge_calls, "デスクトップ版: window.memoria の 6 つの口") {
	Desk desk;
	CHECK_STR(desk.ask(R"({"id":1,"call":"getAutoLaunch"})"), R"({"id":1,"value":false})");
	CHECK_STR(desk.ask(R"({"id":2,"call":"setAutoLaunch","enabled":true})"), R"({"id":2,"value":true})");
	CHECK(desk.is_auto);
	CHECK_STR(desk.ask(R"({"id":3,"call":"getServerPort"})"), R"({"id":3,"value":5199})");
	CHECK_STR(desk.ask(R"({"id":4,"call":"hide"})"), R"({"id":4})");
	CHECK_STR(desk.ask(R"({"id":5,"call":"quit"})"), R"({"id":5})");
	CHECK_EQ(desk.log.size(), std::size_t{ 2 });
	CHECK_STR(desk.ask(R"({"id":6,"call":"getCurrentWifiInfo"})"), R"({"id":6,"value":null})");
	desk.wifi = Wifi{ "うちの WiFi", std::nullopt };
	const std::string answer = desk.ask(R"({"id":7,"call":"getCurrentWifiInfo"})");
	CHECK(answer.starts_with(R"({"id":7,"value":{"ssid":"うちの WiFi","bssid":null,"platform":")"));
}

TEST(desktop_bridge_failure, "デスクトップ版: 窓の側の失敗は、理由を付けて画面へ返す") {
	Desk desk;
	desk.is_broken = true;
	CHECK_STR(desk.ask(R"({"id":1,"call":"setAutoLaunch","enabled":true})"), R"({"id":1,"error":"書けません"})");
}

TEST(desktop_bridge_shape, "デスクトップ版: 形の違う依頼・大きすぎる依頼は受けない") {
	Desk desk;
	for (const std::string& odd : std::vector<std::string>{ "", "{", "null", "[]", "\"quit\"", R"({"call":"quit"})", R"({"id":0,"call":"quit"})", R"({"id":1.5,"call":"quit"})", R"({"id":"1","call":"quit"})",
			 R"({"id":1})", R"({"id":1,"call":"Quit"})", R"({"id":1,"call":["quit"]})", R"({"id":1,"call":"setAutoLaunch"})", R"({"id":1,"call":"setAutoLaunch","enabled":"true"})",
			 R"({"id":1,"call":"quit","more":{"a":{}}})", R"({"id":1,"call":"quit","more":")" + std::string(2000, 'x') + "\"}" }) {
		CHECK_STR(desk.ask(odd), "(refused)");
	}
	CHECK(desk.log.empty());
}

TEST(desktop_bridge_script, "デスクトップ版: 差し込む JS は、自分の本体の番地を確かめる") {
	const std::string script = bridge_script(OwnAddress(5199));
	CHECK(script.find(R"(location.origin !== "http://localhost:5199") return;)") != std::string::npos);
	CHECK(script.find("window !== window.top") != std::string::npos);
	for (const char* name : { "getAutoLaunch", "setAutoLaunch", "getServerPort", "hide", "quit", "getCurrentWifiInfo" }) CHECK(script.find(name) != std::string::npos);
}
