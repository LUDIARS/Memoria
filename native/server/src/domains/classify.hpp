// Domain: browsing-history
#pragma once
//ドメインの先頭のページを取り、何のサイトかを LLM に聞く (server/domain-catalog.ts)
#include <string>

#include "domains/store.hpp"
#include "llm/runner.hpp"
#include "net/public_hop.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::domains {

//先頭のページから、分類の手掛かりにするもの
struct HomePage {
	int status = 0;
	std::string title;
	std::string description;
	std::string body_sample;
};
//取れないか、HTML でなければ chains::Failure (what() は行の error に残す文)。stop での打ち切りは runtime::Stopped
[[nodiscard]] HomePage visit(const std::string& domain, const runtime::StopFlag& stop, const net::PublicNetwork& network = {});
//何のサイトかを LLM に聞く。失敗は std::exception
[[nodiscard]] Patch describe(const std::string& domain, const HomePage& home, llm::Runner& llm, const runtime::StopFlag& stop);

}
