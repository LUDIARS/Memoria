// Domain: ai-hub
#pragma once
//1 日の作業の記録から話題を選び、上位を記事にして、残りをネタとして取っておく (server/ai-hub/digest.ts)
#include <portus/json.hpp>
#include <portus/log.hpp>

#include "ai_hub/writer.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::ai_hub {

struct DigestDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	const Writer& writer;
	EnvLookup env;
	portus::Logger log;
};

//{ articles, seeds }。話題を選ぶ所の失敗は例外のまま。1 本の記事に失敗したら、その話題はネタにする
[[nodiscard]] portus::Json make_digest(const DigestDeps& deps, const std::string& date);

//ネタを 1 つ記事にし、その記事を返す。seed はネタの行
[[nodiscard]] portus::Json write_seed(const DigestDeps& deps, const portus::Json& seed);

}
