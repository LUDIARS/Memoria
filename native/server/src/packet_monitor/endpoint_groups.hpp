// Domain: network-monitor
#pragma once
//宛先を、名前 (無ければ番地) ごとにまとめる。同じ名前へ別の番地やポートで繋いでいても 1 行にする
#include <portus/json.hpp>

#include "packet_monitor/capture_log.hpp"
#include "packet_monitor/summary.hpp"

namespace memoria::server::packet_monitor {

//自分から出したもの。鍵は、通信から取れた名前 → 逆引きの名前 → 番地
[[nodiscard]] portus::Json outbound_groups(const Counts& flows, const SummaryOptions& options, const SummarySources& sources);
//受けたもの。鍵は、逆引きの名前 → 番地
[[nodiscard]] portus::Json inbound_groups(const Counts& flows, const SummaryOptions& options, const SummarySources& sources);

}
