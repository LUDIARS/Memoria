// Domain: line-integration
#pragma once
//Concordia が名乗るための鍵 (server/line-relay/token.ts)。鍵そのものは作ったときに 1 度だけ見せ、DB には SHA-256 だけを置く
#include <optional>
#include <string>

#include "db/schema/schema.hpp"

namespace memoria::server::line_relay {

enum class TokenCheck { ok, not_configured, rejected };

[[nodiscard]] bool is_token_issued(db::Database& db);
//前の鍵は使えなくなる
[[nodiscard]] std::string issue_token(db::Database& db);
void clear_token(db::Database& db);

//Authorization: Bearer <鍵> を確かめる
[[nodiscard]] TokenCheck check_token(db::Database& db, const std::optional<std::string>& authorization);

}
