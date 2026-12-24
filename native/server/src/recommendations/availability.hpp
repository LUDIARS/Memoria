// Domain: daily-briefing
#pragma once
//おすすめを作れる設定になっているか
#include <optional>
#include <string>

#include "config.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::recommendations {

//LLM の設定が足りなくて作れない理由。作れるなら nullopt
[[nodiscard]] std::optional<std::string> why_unavailable(db::SharedDatabase& database, const EnvLookup& env);

}
