// Domain: ai-hub
#pragma once
//記事を Tabula の文書に写す
#include <functional>

#include <portus/json.hpp>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"

namespace memoria::server::ai_hub {

struct TranscribeDeps {
	db::SharedDatabase& database;
	chains::Ledger& chains;
	//記事を Tabula の文書にして、その返事 (note.id と url) を返す
	std::function<portus::Json(const portus::Json& article)> send;
};

//同時に進める数を数える組。対象は記事の番号
inline constexpr const char* kTranscribeLane = "ai-transcribe";

//写して、番号を記事に書き、Tabula の返事をそのまま返す。終わるまで待つ。届かなければ例外
[[nodiscard]] portus::Json transcribe(const TranscribeDeps& deps, const portus::Json& article);
//裏で写す。{ note: { id }, url }
void start_transcribe(const TranscribeDeps& deps, portus::Json article, const chains::WorkPtr& work);

}
