// Domain: daily-briefing
#pragma once
//ブリーフィングを Discord と Hora へ送る (server/briefing/hora.ts と、送り先の選び方)
#include <functional>
#include <string>
#include <vector>

#include "briefing/compose.hpp"
#include "briefing/settings.hpp"
#include "chains/work.hpp"

namespace memoria::server::briefing {

//Discord の #briefing。つながっていない間は、送り先に数えない
struct DiscordOutlet {
	std::function<bool()> is_ready;
	std::function<bool(const std::vector<std::string>& parts)> post;		//送れたか
};

struct Outlets {
	bool discord = false;
	bool hora = false;
	[[nodiscard]] bool any() const { return discord || hora; }
};

//いま送れる先
[[nodiscard]] Outlets available_outlets(const Settings& settings, const DiscordOutlet& discord);
//step の下に送り先ごとの単位を足し、outlets へ送る。戻り値は、実際に届いた先。Hora が動いていないのは失敗にしない
[[nodiscard]] Outlets deliver(const Briefing& briefing, const Outlets& outlets, const std::string& hora_url, const DiscordOutlet& discord, chains::Step& step);

//同時に進める数を数える組。決まった間隔の投稿も、ここに数える
inline constexpr const char* kSendLane = "briefing-send";
inline constexpr const char* kOnlyTarget = "now";

//sections と delivery の単位を足して、いまの材料で文を作り、送る。{ sections, discordPosted, horaPosted }
[[nodiscard]] portus::Json compose_and_deliver(const Materials& materials, const Settings& settings, const DiscordOutlet& discord, chains::Step& step);

}
