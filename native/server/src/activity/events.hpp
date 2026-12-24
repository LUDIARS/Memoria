// Domain: activity-tracking
#pragma once
//活動の記録の表 (activity_events): コミット・LLM への指示・タスクの動き・Discord など
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::activity {

struct NewEvent {
	std::string kind;
	std::string occurred_at;		//ISO の時刻
	std::optional<std::string> source;
	std::optional<std::string> ref_id;		//コミットの番号など。kind と合わせて、同じものは 1 度だけ入る
	std::optional<std::string> content;
	std::optional<portus::Json> metadata;
};

struct Recorded {
	bool is_new = false;
	std::int64_t id = 0;			//is_new でなければ、その前にこの接続で入れた行の番号 (Node 版と同じ)
};

Recorded record(db::Database& db, const NewEvent& event);

//一覧で絞り込める種類か
[[nodiscard]] bool is_listed_kind(std::string_view kind);

//新しい順。kind が無ければ全部
[[nodiscard]] portus::Json recent(db::Database& db, const std::optional<std::string>& kind, double limit);

//1 日分 (この PC の時間帯) を新しい順に。{ items, total, limit, offset }
[[nodiscard]] portus::Json page_on(db::Database& db, const std::string& date, const std::optional<std::string>& kind, double limit, double offset);

}
