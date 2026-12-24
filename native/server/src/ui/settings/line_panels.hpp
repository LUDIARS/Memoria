// Domain: web-frontend
#pragma once
//設定 > 帰宅・出発 / LINE の、LINE の枠 2 つ
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui {

//直接送る LINE (Messaging API)。settings は /api/line/settings
[[nodiscard]] Html line_panel(const portus::Json& settings);

//Concordia が中継する LINE の会話。status は /api/line/relay。いま作ったものは、その応答の中だけに出す
struct IssuedRelay {
	std::string token = {};
	std::string link_code = {};
	portus::Json link_until = {};		//合言葉の切れる時刻
};
[[nodiscard]] Html line_relay_panel(const portus::Json& status, const IssuedRelay& issued);

}
