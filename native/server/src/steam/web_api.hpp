// Domain: activity-tracking
#pragma once
//Steam の API (server/lib/steam-client.ts): 最近遊んだゲームと、番号から名前を引く公開のストア
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::steam {

//置き場所。MEMORIA_STEAM_API_BASE と MEMORIA_STEAM_STORE_BASE が無ければ本物 (見比べの偽の相手のため)
struct ApiBases {
	std::string web_api;
	std::string store;
};
[[nodiscard]] ApiBases api_bases(const EnvLookup& env);

struct PlayedGame {
	double appid = 0;
	std::string name;
	//数か null。無かったことと 0 を分ける
	portus::Json playtime_2weeks_min;
	portus::Json playtime_forever_min;
	portus::Json img_icon_url;
};

struct PlayedGames {
	std::vector<PlayedGame> games;
	std::optional<std::string> error;
};

struct Account {
	std::string api_key;
	std::string steam_id;
};
//直近 2 週間に遊んだもの。失敗は error に入れ、停止だけが runtime::Stopped
[[nodiscard]] PlayedGames recently_played(const std::string& base, const Account& account, const runtime::StopFlag& stop);

struct StoreApp {
	std::string name;
	std::string type;			//game・dlc・demo・tool・music など
	portus::Json header_image;
	portus::Json short_description;
};
struct StoreAnswer {
	std::optional<StoreApp> app;		//error も無ければ、ストアに無いと言われた番号
	std::optional<std::string> error;
};
[[nodiscard]] StoreAnswer store_app(const std::string& base, double appid, const runtime::StopFlag& stop);

}
