// Domain: furusato-gifts
#pragma once
//ふるさと納税の表。Node 版のユーザーアプリ (furusato-nozei) が作ったものと同じ名前と形なので、そのまま引き継げる
#include "db/schema/schema.hpp"

namespace memoria::server::furusato {

inline constexpr const char* kAppId = "furusato-nozei";

//Node 版と同じく、最初に使われたときに作る
void ensure_schema(db::Database& db);

}
