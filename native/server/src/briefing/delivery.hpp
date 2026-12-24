// Domain: daily-briefing
#pragma once
//ブリーフィングを Discord と Hora へ送る (server/briefing/hora.ts と、送り先の選び方)
#include <functional>
#include <string>
#include <vector>

#include "briefing/compose.hpp"
#include "briefing/settings.hpp"
#include "runtime/stop.hpp"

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
//outlets へ送る。戻り値は、実際に届いた先。Hora が動いていないのは失敗にしない
[[nodiscard]] Outlets deliver(const Briefing& briefing, const Outlets& outlets, const std::string& hora_url, const DiscordOutlet& discord, const runtime::StopFlag& stop);

}
