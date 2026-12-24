// Domain: browsing-history
#pragma once
//ドメインの先頭のページを取り、何のサイトかを LLM に聞く (server/domain-catalog.ts)
#include <string>

#include "domains/store.hpp"
#include "llm/runner.hpp"
#include "net/patience.hpp"
#include "net/public_hop.hpp"

namespace memoria::server::domains {

//結果も失敗も Patch で返す (失敗なら status が "error")。本体が終わるための打ち切りだけが runtime::Stopped
[[nodiscard]] Patch classify(const std::string& domain, llm::Runner& llm, const net::CancelFlag& cancel, const net::PublicNetwork& network = {});

}
