// Domain: location-and-presence
#include "wifi/locator.hpp"

#include <atomic>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "canned_server.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

//期待値は、同じ文を Node 版 (wifi-location.ts) に渡した結果
constexpr const char* kNetworks =
	"\r\nインターフェイス名 : Wi-Fi\r\n現在 3 のネットワークが表示されています。\r\n\r\nSSID 1 : 家の 50% 網\r\n    ネットワークの種類            : インフラストラクチャ\r\n"
	"    BSSID 1               : AA:BB:CC:00:11:22\r\n         信号                : 78%\r\n         チャネル           : 6\r\n"
	"    BSSID 2               : aa:bb:cc:00:11:23\r\n         Signal             : 101%\r\n"
	"    BSSID 3               : aa:bb:cc:00:11:24\r\n         信号                : 1234 %  5%\r\n"
	"SSID 2 : aa:bb:cc:dd:ee:ff:00\r\n         Signal             : 5 %\r\n         x : 33%\r\n"
	"    BSSID 1               : AA:bb:CC:00:11:22\r\n         Signal             : 1%\r\n    BSSID 9 : 0a:0b:0c:0d:0e:0g\r\n         Signal : 7%";

std::string shown(const std::vector<wifi::AccessPoint>& points) {
	std::string out;
	for (const wifi::AccessPoint& point : points) out += point.mac_address + (point.signal_dbm ? " " + std::to_string(static_cast<int>(*point.signal_dbm)) : "") + "\n";
	return out;
}

std::string answer(int status, const std::string& body) {
	return "HTTP/1.1 " + std::to_string(status) + " X\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

}

TEST(wifi_access_points, "WiFi からの位置: netsh の一覧を、言語によらずに読む (Node 版と同じ)") {
	CHECK_STR(shown(wifi::parse_access_points(kNetworks)), "aa:bb:cc:00:11:22 -61\naa:bb:cc:00:11:23\naa:bb:cc:00:11:24\naa:bb:cc:dd:ee:ff -83\n");
	for (const auto& [percent, dbm] : { std::pair(0, -100), std::pair(1, -99), std::pair(2, -99), std::pair(3, -98), std::pair(99, -50), std::pair(100, -50) }) {
		CHECK_STR(shown(wifi::parse_access_points("11:22:33:44:55:66\n" + std::to_string(percent) + "%")), "11:22:33:44:55:66 " + std::to_string(dbm) + "\n");
	}
	CHECK(wifi::parse_access_points("").empty());
}

TEST(wifi_locator, "WiFi からの位置: 見つけた場所を渡し、失敗は理由を投げる (要求は Node 版と同じ)") {
	testing_support::CannedServer server({ answer(200, R"({"location":{"lat":35.5,"lng":139.25},"accuracy":20.5})"), answer(403, "だめ"), answer(200, R"({"location":{"lat":"x"}})"), answer(200, "null") });
	const std::map<std::string, std::string, std::less<>> values{ { "MEMORIA_GOOGLE_GEOLOCATION_API_KEY", "k&y 1" }, { "MEMORIA_GOOGLE_GEOLOCATION_BASE", "http://127.0.0.1:" + std::to_string(server.port()) } };
	const EnvLookup env = [&](const char* name) { const auto found = values.find(name); return found == values.end() ? std::nullopt : std::optional(found->second); };
	std::optional<std::string> networks = kNetworks;
	std::vector<wifi::FoundPosition> found;
	const wifi::Locator locator({ env, [&](const std::vector<std::string>&) { return networks; }, std::make_shared<std::atomic<bool>>(false), [&](const wifi::FoundPosition& position) { found.push_back(position); }, portus::Logger{} });
	const auto failure = [&] {
		try {
			locator.locate_once();
		} catch (const std::exception& error) {
			return std::string(error.what());
		}
		return std::string("(ok)");
	};
	CHECK_STR(failure(), "(ok)");
	CHECK_EQ(found.size(), 1u);
	CHECK(found[0].position.at.latitude == 35.5 && found[0].position.at.longitude == 139.25 && found[0].position.accuracy_m == 20.5);
	CHECK(found[0].access_points == 4 && found[0].device_id == "pc-wifi" && found[0].user_id == "me");
	const std::string request = server.requests()[0];
	CHECK(request.starts_with("POST /geolocation/v1/geolocate?key=k%26y%201 HTTP/1.1\r\n"));
	CHECK(request.ends_with(R"({"considerIp":false,"wifiAccessPoints":[{"macAddress":"aa:bb:cc:00:11:22","signalStrength":-61},{"macAddress":"aa:bb:cc:00:11:23"},{"macAddress":"aa:bb:cc:00:11:24"},{"macAddress":"aa:bb:cc:dd:ee:ff","signalStrength":-83}]})"));
	CHECK_STR(failure(), "google geolocation HTTP 403: だめ");
	CHECK_STR(failure(), "google geolocation returned malformed body");
	CHECK_STR(failure(), "google geolocation returned malformed body");
	networks = "11:22:33:44:55:66";
	CHECK_STR(failure(), "too_few_ap (1)");
	networks.reset();
	CHECK(failure() != "(ok)");
	CHECK_EQ(found.size(), 1u);
}

TEST(wifi_locator_settings, "WiFi からの位置: 環境変数の数は下限で止め、読めなければ既定に戻す") {
	const auto read = [](std::map<std::string, std::string, std::less<>> values) {
		return wifi::read_locator_settings([values = std::move(values)](const char* name) { const auto found = values.find(name); return found == values.end() ? std::nullopt : std::optional(found->second); });
	};
	const wifi::LocatorSettings changed = read({ { "MEMORIA_WIFI_INTERVAL_SEC", "5" }, { "MEMORIA_WIFI_MIN_AP", "0" }, { "MEMORIA_WIFI_LOCATION", "off" }, { "MEMORIA_WIFI_DEVICE_ID", "机" } });
	CHECK(changed.interval.count() == 60 && changed.min_access_points == 1 && changed.is_off && changed.device_id == "机");
	const wifi::LocatorSettings unreadable = read({ { "MEMORIA_WIFI_INTERVAL_SEC", "十分" }, { "MEMORIA_WIFI_MIN_AP", "x" } });
	CHECK(unreadable.interval.count() == 600 && unreadable.min_access_points == 2 && !unreadable.is_off);
}
