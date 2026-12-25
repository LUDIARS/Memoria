// Domain: ai-hub
#pragma once
//直近 1 週間の日記・コミット・おすすめ・ニュース・タスクを見て、次の一手を助言させる (server/ai-hub/advice.ts)
#include <functional>
#include <string>
#include <vector>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "llm/runner.hpp"

namespace memoria::server::ai_hub {

//助言の材料。ほかの領域から読む
struct AdviceSources {
	std::function<portus::Json(db::Database& db, const std::string& start, const std::string& end)> diaries;		//古い順
	std::function<portus::Json(db::Database& db)> commits;					//直近 7 日。新しい順に 80 件まで
	std::function<portus::Json(db::Database& db)> latest_recommendation;	//無ければ null
	std::function<portus::Json(db::Database& db)> latest_news_digest;		//無ければ null
	//「これから」のあとに「進行中」、それぞれ limit 件まで。タスクの置き場へ聞きに行くので、DB の鍵を持たずに呼ぶ
	std::function<std::vector<portus::Json>(int limit)> unfinished_tasks;
};

struct AdviceDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	AdviceSources sources;
	chains::Ledger& chains;
	portus::Logger log;
};

//いちばん新しい助言。無ければ null
[[nodiscard]] portus::Json latest_advice(db::Database& db);

//同時に進める数を数える組。助言は 1 つずつしか作らないので、対象も 1 つ
inline constexpr const char* kAdviceLane = "ai-advice";
inline constexpr const char* kAdviceTarget = "latest";

//date までの 7 日を見て作り、いちばん新しい助言を返す。できるまで待つ。
//タスクの置き場に届かなければ、読めなかったと断って作る。ほかの材料と LLM の失敗は例外のまま
[[nodiscard]] portus::Json make_advice(const AdviceDeps& deps, const std::string& date);
void start_advice(const AdviceDeps& deps, const std::string& date, const chains::WorkPtr& work);

}
