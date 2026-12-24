// Domain: web-frontend
#pragma once
//通信の記録: 宛先ごとのまとめ (出ていく通信・入ってくる通信)
#include <cstddef>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/packets/packet_place.hpp"

namespace memoria::server::ui::packet_screen {

//adapters のうち、place が指すもの。無ければ先頭。1 つも無ければ null
[[nodiscard]] const portus::Json& chosen_adapter(const portus::Json& adapters, const PacketPlace& place);
//見ている向きの、宛先の並び
[[nodiscard]] const portus::Json& endpoints_of(const portus::Json& adapter, const PacketPlace& place);

[[nodiscard]] Html traffic_filters(const portus::Json& adapters, const PacketPlace& place);
//offset 番目から少しずつ出す
[[nodiscard]] Html traffic_list(const portus::Json& adapter, const PacketPlace& place, std::size_t offset);

}
