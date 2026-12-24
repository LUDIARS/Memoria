// Domain: line-integration
#pragma once
//Concordia が中継する LINE の webhook の本文から、扱う出来事だけを取り出す (server/line-relay/events.ts)
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::line_relay {

enum class EventType {
	text,			//発言
	postback,		//確認のボタン
	greeting,		//友だちになった、グループに呼ばれた
	leave,			//グループから外された
	members,		//グループの人の出入り。返事はしない
};

struct Event {
	EventType type = EventType::members;
	std::string talk;							//"user:<ID>" / "group:<ID>" / "room:<ID>"
	std::optional<std::string> reply_token;		//返事をしてよい出来事だけが持つ
	std::string content;						//発言 (ボットへのメンションを外したもの) か、ボタンの data
};

//{ events: [...] } の形でなければ nullopt。知らない出来事 (スタンプ・画像など) は読み捨てる
[[nodiscard]] std::optional<std::vector<Event>> parse_events(const portus::Json& body);

}
