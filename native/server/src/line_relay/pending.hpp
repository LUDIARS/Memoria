// Domain: line-integration
#pragma once
//「はい」「やめる」のボタンを待っている操作 (server/line-relay/pending.ts)。1 度だけ取り出せる
#include <cstdint>
#include <optional>
#include <string>

#include "db/schema/schema.hpp"

namespace memoria::server::line_relay {

enum class PendingAction { task, diary };

struct Pending {
	std::string id;
	PendingAction action = PendingAction::task;
	std::string text;
};

//戻り値はボタンに入れる番号
[[nodiscard]] std::string add_pending(db::Database& db, const std::string& talk, PendingAction action, const std::string& text, std::int64_t now_ms);
//同じトークの、期限の内のもの。残したまま見る
[[nodiscard]] std::optional<Pending> find_pending(db::Database& db, const std::string& talk, const std::string& id, std::int64_t now_ms);
void remove_pending(db::Database& db, const std::string& id);
//同じトークの、期限の内のものを取り出して消す
[[nodiscard]] std::optional<Pending> take_pending(db::Database& db, const std::string& talk, const std::string& id, std::int64_t now_ms);

}
