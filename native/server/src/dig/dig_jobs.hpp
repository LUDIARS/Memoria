// Domain: feed-ingestion
#pragma once
//ディグを裏で動かす。3 つを並べて走らせ、済んだものから行に書く (画面はそれを順に見せる)
//  1. 検索結果のページを読む (LLM なし)
//  2. 下見: 検索結果の一覧だけを LLM に返させる
//  3. 本調査: ページを読ませて、要約と出典を作る。待ち行列で 1 つずつ動かす (1 と 2 は順番を待たない)
#include <optional>
#include <string>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "dig/web_search.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "push/notice.hpp"

namespace memoria::server::dig {

struct DigDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	chains::Ledger& chains;
	jobs::FifoQueue& queue;
	SearchSites sites;
	push::Notify notify;
};

//もうある行 (dig_sessions) の、調べること
struct Question {
	double id = 0;
	std::string query;
	std::string engine;
	std::optional<std::string> theme;
};

inline constexpr const char* kDigLane = "dig";

//deps の中身は、台帳の join が済むまで生かしておく
void start_dig(const DigDeps& deps, const Question& question, const chains::WorkPtr& work);

}
