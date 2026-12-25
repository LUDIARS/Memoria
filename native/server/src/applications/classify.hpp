// Domain: activity-tracking
#pragma once
//実行ファイルの名前から、何のアプリかを LLM に聞く (server/app-catalog.ts)
#include <string>
#include <vector>

#include "applications/store.hpp"
#include "llm/runner.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::applications {

struct Process {
	std::string name;							//"Code.exe"
	std::vector<std::string> recent_titles;		//手掛かりにする窓の題名。先頭の 3 つだけを使う
};

//失敗は std::exception、stop での打ち切りは runtime::Stopped
[[nodiscard]] Classification classify(const Process& process, llm::Runner& llm, const runtime::StopFlag& stop);

}
