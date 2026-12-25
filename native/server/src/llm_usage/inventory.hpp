// Domain: llm-observatory
#pragma once
//手元の道具の数: スキル・メモリ・Genius のカード・判断の記録・手元の LLM のモデル (server/llm-usage/inventory.ts・inventory-store.ts)。1 日に 1 行
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "llm/llm_config.hpp"

namespace memoria::server::llm_usage {

struct InventorySnapshot {
	std::string captured_at;
	double skill_count = 0;
	double memory_count = 0;
	std::optional<double> genius_card_count;
	double judgment_log_count = 0;
	portus::Json local_llms;		//[{ configuredModel, available, models: [{ id }] }]
	std::vector<std::string> source_errors;		//番地や返事の中身は入れない
};

struct InventoryDeps {
	db::SharedDatabase& database;
	EnvLookup env;
	llm::Config llm;
};

//数えるものごとに step の下の単位にする。相手が答えなければ、その項目を「分からない」にして続ける。停止は runtime::Stopped
[[nodiscard]] InventorySnapshot capture_inventory(const InventoryDeps& deps, chains::Step& step);

void save_inventory(db::Database& db, const InventorySnapshot& snapshot);
//新しい順に 90 日分。前の行との差も付ける
[[nodiscard]] portus::Json inventory_history(db::Database& db);

}
