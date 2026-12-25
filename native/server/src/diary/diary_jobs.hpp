// Domain: memo-and-diary
#pragma once
//日記を裏で作る。段ごとの進み具合は、チェーンの単位として画面に見せる
//  集計と GitHub のコミット (並列) → 作業内容 (LLM) → ハイライト (LLM)
#include <string>
#include <vector>

#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "diary/entries.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "push/notice.hpp"

namespace memoria::server::diary {

struct DiaryDeps {
	db::SharedDatabase& database;
	const Entries& entries;
	llm::Runner& llm;
	chains::Ledger& chains;
	jobs::FifoQueue& queue;
	EnvLookup env;
	push::Notify notify;
};

inline constexpr const char* kDiaryLane = "diary";

//improve は、この回だけの指示。無ければ空
void enqueue_diary(const DiaryDeps& deps, const std::string& date, const std::string& improve);
//台帳に載せてある仕事として積む
void enqueue_diary(const DiaryDeps& deps, const std::string& date, const std::string& improve, const chains::WorkPtr& work);

//前に終わったときに途中だった日記を積み直して、その日付を返す。生成を始めていない日 (メモだけの日) は積まない。14 日より前のものは、材料が残っていないことがあるので諦める
std::vector<std::string> enqueue_pending_diaries(const DiaryDeps& deps);

}
