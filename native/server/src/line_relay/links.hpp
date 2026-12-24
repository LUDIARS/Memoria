// Domain: line-integration
#pragma once
//「つなぐ」ための 6 桁のコードと、つないだトーク (server/line-relay/links.ts)。
//つないだトークの発言は、この Memoria の利用者の操作として扱う
#include <cstdint>
#include <string>

#include "db/schema/schema.hpp"

namespace memoria::server::line_relay {

enum class Redeemed { linked, unknown, expired, used };

struct LinkCode {
	std::string code;
	std::string expires_at;
};

//新しいコードを出す。まだ使われていない前のコードは消えるので、使えるコードはいつも 1 つ
[[nodiscard]] LinkCode issue_link_code(db::Database& db, std::int64_t now_ms);
//期限の内で、まだ使われていなければ、トークをつなぐ
[[nodiscard]] Redeemed redeem_link_code(db::Database& db, const std::string& talk, const std::string& code, std::int64_t now_ms);

[[nodiscard]] bool is_linked(db::Database& db, const std::string& talk);
//つながりと確認待ちを消す。つながっていたら true
[[nodiscard]] bool forget_talk(db::Database& db, const std::string& talk);
[[nodiscard]] std::int64_t count_linked(db::Database& db);

}
