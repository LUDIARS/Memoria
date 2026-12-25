// Domain: network-monitor
//Sysmon の記録・通信の鍵・相手を推し量った返事
#include "../fuzz_input.hpp"
#include "packet_monitor/capture_log.hpp"
#include "packet_monitor/identification.hpp"
#include "packet_monitor/inspection.hpp"
#include "packet_monitor/sysmon_event.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	const std::string text = fuzz::utf8(data, size);
	(void)packet_monitor::parse_sysmon_event(text);
	(void)packet_monitor::parse_flow(text);
	(void)packet_monitor::is_inspectable(text);
	(void)packet_monitor::has_answer(text);
	(void)packet_monitor::read_endpoint_reply(text).dump();
	(void)packet_monitor::read_process_reply(text).dump();
	return 0;
}
