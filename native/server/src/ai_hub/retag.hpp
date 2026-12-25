// Domain: ai-hub
#pragma once
//記事のタグを、LLM に付け直させる
#include <portus/json.hpp>

#include "ai_hub/digest.hpp"
#include "chains/ledger.hpp"

namespace memoria::server::ai_hub {

//同時に進める数を数える組
inline constexpr const char* kRetagLane = "ai-retag";

//id の記事か、id が数でなければ、LLM の付けたタグの無い全部。終わるまで待つ。1 件ずつ順に直す。{ updated, considered }。
//リポジトリの名前のタグは残す。直せなかった記事のタグは、前のまま
[[nodiscard]] portus::Json retag(const DigestDeps& deps, const portus::Json& id);
//裏で直す。10 件ずつの束を並べ、1 度に 100 件まで。{ updated, considered, remaining }
void start_retag(const DigestDeps& deps, const portus::Json& id, const chains::WorkPtr& work);

}
