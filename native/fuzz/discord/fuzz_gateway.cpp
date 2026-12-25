// Domain: discord-integration
//Discord から届く文。1 行が 1 通
#include "../fuzz_input.hpp"
#include "discord/gateway_protocol.hpp"
#include "discord/message_router.hpp"

using namespace memoria;
using namespace memoria::server;

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	discord::GatewayProtocol gateway("token");
	gateway.connected();
	fuzz::for_each_line(fuzz::text(data, size), [&](std::string_view line) {
		const discord::GatewayProtocol::Reaction reaction = gateway.receive(line);
		if (reaction.heartbeat_interval_ms) fuzz::require(*reaction.heartbeat_interval_ms > 0, "心拍の間隔が 0 以下");
		if (reaction.event) (void)reaction.event->data.dump();
		(void)gateway.heartbeat_due();
		if (reaction.recovery != discord::Recovery::none) gateway.connected();
	});
	(void)discord::first_web_address(fuzz::utf8(data, size));
	return 0;
}
