// Domain: personality-export
#pragma once
//性格の傾向を外 (Voluptas) へ渡すための鍵 (server/personality-export/share-token.ts)。DB にはハッシュだけを残し、鍵そのものは発行の応答で 1 度だけ返す
#include <cstdint>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::personality {

//新しい鍵を作る。前の鍵は使えなくなる。{ token, issuedAt, expiresAt }
[[nodiscard]] portus::Json issue_token(db::Database& db, std::int64_t now_ms);
void revoke_token(db::Database& db);
//{ hasToken, issuedAt, expiresAt }
[[nodiscard]] portus::Json token_status(db::Database& db);
//いまの鍵で、期限の前か
[[nodiscard]] bool is_valid_token(db::Database& db, const std::string& presented, std::int64_t now_ms);

}
