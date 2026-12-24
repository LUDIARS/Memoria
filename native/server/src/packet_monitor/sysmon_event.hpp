// Domain: network-monitor
#pragma once
//Sysmon の「繋いだ」記録 (Event 3) の XML を読む。取り出すところは OS ごとに違うが、読み方はここだけ
#include <optional>
#include <string_view>

#include "packet_monitor/process_traffic.hpp"

namespace memoria::server::packet_monitor {

//<Event><EventData><Data Name='Image'>…</Data>…</EventData></Event>。形が違えば nullopt
[[nodiscard]] std::optional<Connection> parse_sysmon_event(std::string_view xml);

}
