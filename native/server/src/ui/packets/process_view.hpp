// Domain: web-frontend
#pragma once
//通信の記録: プロセスごとの通信
#include <cstddef>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/packets/packet_place.hpp"

namespace memoria::server::ui::packet_screen {

//期間は 1〜60 分。書いていなければ 5 分
[[nodiscard]] std::string process_minutes(const PacketPlace& place);

[[nodiscard]] Html process_filters(const PacketPlace& place);
//report は /api/packet-monitor/processes の応答
[[nodiscard]] Html process_list(const portus::Json& report, const PacketPlace& place, std::size_t offset);
[[nodiscard]] Html process_detail(const portus::Json& report, const PacketPlace& place);

}
