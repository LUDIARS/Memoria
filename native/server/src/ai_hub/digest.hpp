// Domain: ai-hub
#pragma once
//1 日の作業の記録から話題を選び、上位を記事にして、残りをネタとして取っておく (server/ai-hub/digest.ts)
#include <string>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "ai_hub/writer.hpp"
#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::ai_hub {

struct DigestDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	const Writer& writer;
	chains::Ledger& chains;
	EnvLookup env;
	portus::Logger log;
};

//同時に進める数を数える組。対象は、作る日とネタの番号
inline constexpr const char* kDigestLane = "ai-digest";
inline constexpr const char* kSeedLane = "ai-seed";

//{ articles, seeds }。できるまで待つ。記事は 1 本ずつ順に書く。
//話題を選ぶ所の失敗は例外のまま。1 本の記事に失敗したら、その話題はネタにする
[[nodiscard]] portus::Json make_digest(const DigestDeps& deps, const std::string& date);
//裏で作る。記事は並べて書き、結果の記事には本文を入れない (10 本分だと、チェーンの結果の上限を超えることがある)
void start_digest(const DigestDeps& deps, const std::string& date, const chains::WorkPtr& work);

//ネタを 1 つ記事にして保存し、その記事を返す。できるまで待つ。seed はネタの行
[[nodiscard]] portus::Json write_seed(const DigestDeps& deps, const portus::Json& seed);
void start_seed(const DigestDeps& deps, portus::Json seed, const chains::WorkPtr& work);

}
