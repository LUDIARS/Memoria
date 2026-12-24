// Domain: web-frontend
//通信の記録のプロセスの画面 (Linux では中身が空になるので、作った応答で見る) と、設定の 1 つだけを入れ替える所
#include <cstddef>
#include <string>

#include <portus/json.hpp>

#include "test.hpp"
#include "ui/packets/packet_place.hpp"
#include "ui/packets/process_view.hpp"
#include "ui/settings/presence_rules.hpp"

using portus::Json;
using namespace memoria::server;
using ui::packet_screen::PacketPlace;

namespace {

Json flow(int number) {
	return Json::object({ { "proto", "TCP" }, { "remote_ip", "203.0.113." + std::to_string(number) }, { "remote_port", 443 }, { "count", 1200 }, { "source", Json::array({ "tcp_state", "sysmon" }) } });
}

Json report() {
	Json processes = Json::array();
	Json flows = Json::array();
	for (int i = 0; i < 40; ++i) flows.push_back(flow(i));
	processes.push_back(Json::object({
		{ "process", "a & <b>.exe" }, { "pids", Json::array({ 4, 1234 }) }, { "paths", Json::array({ "C:\\日本語\\a.exe" }) }, { "outbound", flows }, { "inbound", Json::array() }, { "total_count", 48000 },
	}));
	processes.push_back(Json::object({ { "process", "svchost.exe" }, { "pids", Json::array({ 8 }) }, { "paths", Json::array() }, { "outbound", Json::array() }, { "inbound", Json::array({ flow(200) }) }, { "total_count", 1200 } }));
	return Json::object({ { "reason", "Sysmon 取得失敗 <x>" }, { "processes", processes } });
}

PacketPlace place(const std::string& search, const std::string& opened) {
	return { .view = "apps", .adapter = "", .minutes = "", .search = search, .only = "", .live = "", .opened = opened };
}

Json rule(const std::string& id) {
	return Json::object({ { "id", id }, { "name", id } });
}

}

TEST(ui_packet_processes, "通信の記録: プロセスの一覧は、名前・場所・相手の番地で絞れる") {
	const std::string all = ui::packet_screen::process_list(report(), place("", ""), 0).str();
	CHECK(all.contains("a &amp; &lt;b&gt;.exe"));
	CHECK(all.contains("出 48,000・入 0"));
	CHECK(all.contains("場所は分かりません"));
	CHECK(all.contains("Sysmon 取得失敗 &lt;x&gt;"));
	CHECK(!ui::packet_screen::process_list(report(), place("SVCHOST", ""), 0).str().contains("a &amp;"));
	CHECK(!ui::packet_screen::process_list(report(), place("203.0.113.7", ""), 0).str().contains("svchost"));
	CHECK(ui::packet_screen::process_list(report(), place("無い", ""), 0).str().contains("当てはまるプロセスはありません"));
}

TEST(ui_packet_process_detail, "通信の記録: プロセスの詳しい様子は、相手を全部出し、AI には上から 8 件だけを渡す") {
	const std::string detail = ui::packet_screen::process_detail(report(), place("", "a & <b>.exe")).str();
	CHECK(detail.contains("4, 1234"));
	CHECK(detail.contains("C:\\日本語\\a.exe"));
	CHECK(detail.contains("<code>203.0.113.39</code>"));
	CHECK(detail.contains("いまの接続・Sysmon"));
	CHECK(detail.contains("&quot;remote_ip&quot;:&quot;203.0.113.7&quot;"));
	CHECK(!detail.contains("&quot;remote_ip&quot;:&quot;203.0.113.8&quot;"));
	CHECK(ui::packet_screen::process_detail(report(), place("", "無い")).empty());
	CHECK(ui::packet_screen::process_detail(report(), place("", "svchost.exe")).str().contains("取れませんでした"));
}

TEST(ui_packet_place, "通信の記録: 見方を替えると開いていたものは閉じ、期間は選べるものが違うときだけ戻る") {
	const PacketPlace traffic{ .view = "out", .adapter = "3", .minutes = "360", .search = "a b", .only = "new", .live = "1", .opened = "x" };
	CHECK_EQ(traffic.with_view("in").address(), "/ui/userapps/packets?view=in&adapter=3&minutes=360&q=a+b&only=new&live=1");
	CHECK_EQ(traffic.with_view("apps").with_live(false).address(), "/ui/userapps/packets?view=apps&adapter=3&q=a+b&only=new");
}

TEST(ui_presence_rules, "帰宅と出発: 決まりを 1 つだけ入れ替え・足し・除く。もう無いものを直そうとしたら断る") {
	const Json rules = Json::array({ rule("a"), rule("b") });
	CHECK_EQ(ui::presence_screen::with_rule(rules, "a", rule("z")).dump(), R"([{"id":"z","name":"z"},{"id":"b","name":"b"}])");
	CHECK_EQ(ui::presence_screen::with_rule(rules, "a", {}).dump(), R"([{"id":"b","name":"b"}])");
	CHECK_EQ(ui::presence_screen::with_rule(rules, "", rule("")).items().size(), std::size_t{ 3 });
	CHECK_THROWS(ui::presence_screen::with_rule(rules, "c", rule("c")));
	CHECK_THROWS(ui::presence_screen::with_rule(rules, "", {}));
}
