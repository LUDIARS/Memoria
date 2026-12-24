// Domain: web-frontend
#pragma once
//通信の記録: AI の見立てと、tshark で見た中身。右の枠の同じ id の場所へ入る
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::packet_screen {

[[nodiscard]] Html no_answer();
//answer は /api/packet-monitor/identify-with-ai の応答。「この名前で登録」も付ける
[[nodiscard]] Html endpoint_answer(const std::string& key, const portus::Json& answer);
//answer は /api/packet-monitor/identify-process の応答
[[nodiscard]] Html process_answer(const portus::Json& answer);

[[nodiscard]] Html no_inspection();
//result は /api/packet-monitor/inspect の応答
[[nodiscard]] Html inspection_result(const portus::Json& result);

}
