// Domain: spending-log
#pragma once
//支出の記録の読み書きと、日ごとのまとめ (server/spending-log/store.ts)
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::spending_log {

struct Filter {
	std::optional<std::string> date_from = {};
	std::optional<std::string> date_to = {};
	std::optional<std::string> source_kind = {};		//"receipt" か "transaction"
	std::optional<std::string> relay_scope = {};
};

struct Replaced {
	std::size_t written = 0;
	std::int64_t removed = 0;
};

//取り込んだ期間を置き換える。その期間にあって、取り込んだ中に無い行は消す。exported は check_export を通したもの
Replaced replace_range(db::Database& db, const portus::Json& exported, const std::string& synced_at, bool has_consent);

//新しい順。contract.hpp の形の配列。形の違う行があれば std::runtime_error
[[nodiscard]] portus::Json list_records(db::Database& db, const Filter& filter);

//日と通貨ごとの合計と、その中の店ごとの合計
[[nodiscard]] portus::Json summarize_days(const portus::Json& records);

//同意の切り替えを、保存済みの行にも付ける。直した行の数を返す
std::int64_t apply_consent(db::Database& db, bool has_consent);

}
