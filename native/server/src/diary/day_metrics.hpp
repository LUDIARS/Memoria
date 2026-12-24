// Domain: memo-and-diary
#pragma once
//1 日の集計。日記の画面 (live_metrics) と、日記を書く LLM への材料の両方に使う (server/diary.ts の aggregateDay)
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

enum class Lists {
	first_page,		//しおりとディグは 10 件ずつ。続きは別の経路で取る
	all,
};

[[nodiscard]] portus::Json aggregate_day(db::Database& db, const std::string& date, Lists lists);

}
