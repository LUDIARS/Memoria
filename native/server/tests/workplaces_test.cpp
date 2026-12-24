// Domain: location-and-presence
#include "wifi/report.hpp"
#include "wifi/wired.hpp"
#include "workplaces/checkin.hpp"
#include "workplaces/work_sessions.hpp"

#include <iterator>
#include <string>
#include <utility>

#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

std::string shown(const std::optional<wifi::Wifi>& found) {
	return found ? found->ssid.value_or("-") + "|" + found->bssid.value_or("-") : "none";
}

db::Database workplace_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	db.exec(R"sql(
		INSERT INTO work_locations (name, latitude, longitude, wifi_ssids, is_home, radius_m, created_at) VALUES
			('自宅', 35.7, 139.7, 'Home', 1, NULL, '2026-01-01 00:00:00'),
			('会社', 35.68, 139.76, 'Work , work-5G', 0, 100, '2026-01-02 00:00:00'))sql");
	return db;
}

}

TEST(wifi_netsh, "WiFi: netsh の出力から名前と BSSID を読む") {
	CHECK_STR(shown(wifi::parse_netsh("\r\n    名前                   : Wi-Fi\r\n    状態                   : 接続されました\r\n    SSID                   : My: Net  \r\n    BSSID                  : aa:bb:cc:dd:ee:ff\r\n    チャネル : 36\r\n")), "My: Net|aa:bb:cc:dd:ee:ff");
	CHECK_STR(shown(wifi::parse_netsh("SSID名 : x\nSSIDx : 1\n")), "x|-");
	CHECK_STR(shown(wifi::parse_netsh("    AP BSSID : aa\n    SSID :\n    SSID : \n")), "none");
	CHECK_STR(shown(wifi::parse_netsh("")), "none");
	CHECK_STR(shown(wifi::windows_wifi([](const auto& argv) -> std::optional<std::string> { return argv[0] == "netsh" && argv.size() == 4 ? "SSID : a" : ""; })), "a|-");
	CHECK_STR(shown(wifi::windows_wifi([](const auto&) -> std::optional<std::string> { return std::nullopt; })), "none");
}

TEST(wired_names, "有線: 差し込み口の名前の見分け (Node 版の正規表現と同じ)") {
	constexpr std::pair<const char*, bool> kNames[] = {
		{ "eth0", true }, { "eth", false }, { "Ethernet 2", true }, { "イーサネット 3", true }, { "enp3s0", true }, { "eno1", true }, { "en0", false }, { "en1", false }, { "en10", false },
		{ "Wi-Fi", false }, { "wi fi 2", false }, { "vEthernet (WSL)", false }, { "Tailscale", false }, { "Local Area Connection", true }, { "lo", false }, { "docker0", false },
		{ "br-eth1", true }, { "Bluetooth ネットワーク接続", false }, { "WLAN0", false }, { "vethabc1", false }, { "Area local", false },
	};
	for (const auto& [name, is_wired] : kNames) {
		if (wifi::is_wired_name(name) != is_wired) testing::report_failure(__FILE__, __LINE__, name);
	}
	CHECK(wifi::has_wired_connection({ { "イーサネット", false, { "fe80::1", "192.168.0.5" } } }));
	CHECK(!wifi::has_wired_connection({ { "イーサネット", false, { "fe80::1", "169.254.3.4" } }, { "eth0", true, { "10.0.0.1" } }, { "eth1", false, {} }, { "wlan0", false, { "10.0.0.2" } } }));
}

TEST(wifi_checkin_wired, "チェックイン: 登録の無い WiFi でも、有線なら自宅とみなす") {
	db::Database db = workplace_db();
	const Json home = workplaces::check_in_by_wifi(db, "Cafe", true, 0);
	CHECK_STR(home.at("source").as_string(), "wired");
	CHECK_EQ(home.at("changed"), Json(true));
	CHECK_STR(testing_support::scalar_text(db, "SELECT value FROM app_settings WHERE key = 'workplace.current.source'"), "wired:home");
	CHECK_EQ(workplaces::check_in_by_wifi(db, "Cafe", true, 0).at("changed"), Json(false));
	CHECK_STR(workplaces::check_in_by_wifi(db, "WORK-5g", true, 0).at("source").as_string(), "wifi");
	CHECK_EQ(workplaces::check_in_by_wifi(db, "Cafe", false, 0).at("matched"), Json(false));
	CHECK_STR(testing_support::scalar_text(db, "SELECT value FROM app_settings WHERE key = 'workplace.current.id'"), "2");
}

TEST(work_session_rules, "仕事のまとまり: 60 分以上だけを並べ、自宅は活動があるときだけ仕事とみなす") {
	db::Database db = workplace_db();
	const std::pair<const char*, const char*> kFixes[] = {
		{ "2026-03-05T03:00:00.000Z", "35.68, 139.76" }, { "2026-03-05T03:30:00.000Z", "35.6801, 139.76" }, { "2026-03-05T04:10:00.000Z", "35.68, 139.7601" },
		{ "2026-03-05T05:40:00.000Z", "35.7, 139.7" }, { "2026-03-05T06:00:00.000Z", "35.7, 139.7" },
	};
	for (const auto& [at, spot] : kFixes) db.exec("INSERT INTO gps_locations (recorded_at, lat, lon) VALUES ('" + std::string(at) + "', " + spot + ")");
	const Json quiet = workplaces::work_sessions(db, "2026-03-05");
	CHECK_EQ(quiet.at("items").items().size(), std::size_t{ 1 });
	const Json& office = quiet.at("items").items().at(0);
	CHECK_STR(office.at("workplace_name").as_string(), "会社");
	CHECK_EQ(office.at("duration_min"), Json(160));		//移った先の最初の点の時刻まで
	CHECK_EQ(office.at("points_count"), Json(3));
	CHECK_STR(quiet.at("tallies").dump(), R"({"home_minutes":20,"workplace_minutes":160,"by_workplace":{"会社":160,"自宅":20}})");
	CHECK_STR(workplaces::work_sessions(db, "2026-03-09").dump(), R"({"date":"2026-03-09","items":[]})");
}
