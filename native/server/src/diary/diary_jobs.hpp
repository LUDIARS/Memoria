// Domain: memo-and-diary
#pragma once
//日記を裏で作る。1 日分を 4 つの仕事に分けて積む (画面が進み具合を見られるように)
//  集計 → GitHub のコミット → 作業内容 (LLM) → ハイライト (LLM)
#include <cstddef>
#include <string>
#include <vector>

#include "config.hpp"
#include "db/shared_database.hpp"
#include "diary/entries.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "push/notice.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::diary {

struct DiaryDeps {
	db::SharedDatabase& database;
	const Entries& entries;
	llm::Runner& llm;
	jobs::FifoQueue& queue;
	EnvLookup env;
	runtime::StopFlag stop;
	push::Notify notify;
};

inline constexpr std::size_t kDiaryStages = 4;

//improve は、この回だけの指示。無ければ空
void enqueue_diary(const DiaryDeps& deps, const std::string& date, const std::string& improve);

//前に終わったときに途中だった日記を積み直して、その日付を返す。生成を始めていない日 (メモだけの日) は積まない。14 日より前のものは、材料が残っていないことがあるので諦める
std::vector<std::string> enqueue_pending_diaries(const DiaryDeps& deps);

}
