// Domain: home-presence-notice
#pragma once
//知らせの送り先 (server/shared/notify-sink.ts)。送り方は、それぞれの領域が関数で渡す
#include <array>
#include <functional>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::home_presence {

//Discord で選べるチャンネルの種類
inline constexpr std::array kDiscordChannels = { "announce", "task", "memo", "bookmark", "meal", "recommend", "activity" };

struct Destination {
	bool is_line = false;			//false なら Discord
	std::string channel;			//Discord のときだけ

	bool operator==(const Destination&) const = default;
	[[nodiscard]] const char* kind() const { return is_line ? "line" : "discord"; }
};
//知らない種類と重なりを除く。知らないチャンネルは announce にする
[[nodiscard]] std::vector<Destination> destinations_from(const portus::Json& value);
[[nodiscard]] portus::Json to_json(const std::vector<Destination>& destinations);

//送れたかを返す。送れない理由が分かっていれば std::exception。動いていない間は空にしておく
struct Senders {
	std::function<bool(const std::string& text)> line;
	std::function<bool(const std::string& channel, const std::string& text)> discord;
	std::function<bool()> is_discord_ready = {};		//Bot は途中でつながるので、送る前に聞く。空なら、いつでも送れる
};

struct SendResult {
	const char* kind;
	bool is_ok = false;
	std::string reason;		//送れなかったときだけ
	const char* failure = "";		//その種類。not-connected・refused・unreachable
};
//失敗は結果に入れる。停止は runtime::Stopped
[[nodiscard]] SendResult send_one(const Destination& destination, const std::string& text, const Senders& senders);
//1 つの失敗で、ほかの送り先を止めない
[[nodiscard]] std::vector<SendResult> send_to(const std::vector<Destination>& destinations, const std::string& text, const Senders& senders);

}
