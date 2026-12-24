// Domain: web-frontend
#pragma once
//通信の記録: 右に開く、宛先 1 つの詳しい様子
#include <cstddef>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/packets/packet_place.hpp"

namespace memoria::server::ui::packet_screen {

//place.opened が見つからなければ空
[[nodiscard]] Html endpoint_detail(const portus::Json& adapter, const PacketPlace& place, std::size_t flow_offset);

}
