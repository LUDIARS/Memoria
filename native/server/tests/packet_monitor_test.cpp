// Domain: network-monitor
//通信の記録: 見比べ (packet-monitor・llm.mjs の packets) で届かない所。Sysmon の記録・名前引きの待ち方・控え
#include "packet_monitor/process_traffic.hpp"
#include "packet_monitor/reverse_names.hpp"
#include "packet_monitor/sysmon_event.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "test.hpp"

using namespace memoria::server;
using namespace std::chrono_literals;

namespace {

constexpr const char* kEvent = R"xml(<Event xmlns='http://schemas.microsoft.com/win/2004/08/events/event'><System><Provider Name='Microsoft-Windows-Sysmon' Guid='{0}'/><EventID>3</EventID></System>
<EventData><Data Name='RuleName'>-</Data><Data Name='ProcessId'>1234</Data><Data Name='Image'>C:\Program Files\A &amp; B\日本 語.exe</Data><Data Name='Protocol'>tcp</Data><Data Name='Initiated'>true</Data>
<Data Name='SourceIp'>192.0.2.1</Data><Data Name='SourcePort'>50001</Data><Data Name='DestinationIp'>203.0.113.5</Data><Data Name='DestinationHostname'></Data><Data Name='DestinationPort'>443</Data></EventData></Event>)xml";

}

TEST(packet_sysmon_event, "通信の記録: Sysmon の記録 1 件の読み方") {
	const std::optional<packet_monitor::Connection> event = packet_monitor::parse_sysmon_event(kEvent);
	CHECK(event.has_value());
	if (!event) return;
	CHECK_STR(event->path, "C:\\Program Files\\A & B\\日本 語.exe");
	CHECK_STR(event->process, "日本 語.exe");
	CHECK_STR(event->protocol, "TCP");		//ソケットの一覧と突き合わせられる形
	CHECK_STR(event->remote_address, "203.0.113.5");
	CHECK_STR(event->initiated, "true");
	CHECK_EQ(event->pid, 1234);
	CHECK_EQ(event->local_port, 50001);
	CHECK_EQ(event->remote_port, 443);

	const auto unnamed = packet_monitor::parse_sysmon_event("<Event><EventData><Data Name='ProcessId'>x</Data><Data>5</Data></EventData></Event>");
	CHECK(unnamed && unnamed->process == "?" && unnamed->pid == 0);
	CHECK(!packet_monitor::parse_sysmon_event("<Event><System/></Event>"));
	CHECK(!packet_monitor::parse_sysmon_event("壊れた"));
	CHECK(!packet_monitor::parse_sysmon_event("<Event><EventData><Data Name='x"));
}

TEST(packet_process_watch, "通信の記録: プロセスの一覧は、同じ長さで聞かれたら 30 秒は読み直さない") {
	std::vector<double> asked;
	packet_monitor::ProcessWatch watch([&](double minutes) {
		asked.push_back(minutes);
		return packet_monitor::ConnectionSnapshot{};
	});
	for (const double minutes : { 5.0, 5.0, 0.5, 1.0, 100.0, 60.0, 5.0 }) (void)watch.report(minutes);
	CHECK(asked == std::vector<double>({ 5, 1, 60, 5 }));
}

TEST(packet_reverse_names, "通信の記録: 名前引きは、遅い番地を待たず、答えを覚えておく") {
	struct Shared {
		std::atomic<int> calls{ 0 };
		std::atomic<bool> is_open{ false };
	};
	const auto shared = std::make_shared<Shared>();
	packet_monitor::ReverseNames names([shared](const std::string& address) -> std::string {
		++shared->calls;
		if (address == "fails") throw std::runtime_error("引けない");
		while (address.starts_with("slow") && !shared->is_open) std::this_thread::sleep_for(1ms);
		return "name-" + address;
	});
	const auto first = names.names_of({ "a", "slow", "a", "fails" }, 200ms);
	CHECK_EQ(first.size(), std::size_t{ 3 });
	CHECK_STR(first.at("a"), "name-a");
	CHECK_STR(first.at("slow"), "");
	CHECK_STR(first.at("fails"), "");
	CHECK_EQ(shared->calls.load(), 3);

	shared->is_open = true;
	CHECK_STR(names.names_of({ "slow" }, 5s).at("slow"), "");		//時間切れも覚えている
	CHECK_EQ(shared->calls.load(), 3);
	CHECK_STR(names.names_of({ "slow" }, 5s, true).at("slow"), "name-slow");
	CHECK_STR(names.names_of({ "slow" }, 0ms).at("slow"), "name-slow");

	//答えの来ないものが並んで順番が回らなかった番地は、次に聞かれたときに引く
	shared->is_open = false;
	std::vector<std::string> many;
	for (int i = 0; i < 40; ++i) many.push_back("slow-" + std::to_string(i));
	many.emplace_back("last");
	CHECK_STR(names.names_of(many, 50ms).at("last"), "");
	shared->is_open = true;
	CHECK_STR(names.names_of({ "last" }, 5s).at("last"), "name-last");
	CHECK_STR(names.names_of({ "slow-0" }, 5s).at("slow-0"), "");
}
