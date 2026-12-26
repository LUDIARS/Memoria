// Domain: environment-sensing
#pragma once
//食事の記録の表 (meals)。写真の無い食事は photo_path が空文字列
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/json_row.hpp"
#include "meals/location.hpp"

namespace memoria::server::meals {

struct NewMeal {
	std::string photo_path;
	std::string eaten_at;
	const char* eaten_at_source = "manual";
	Location location;
	std::optional<std::string> description;
	std::optional<double> calories;
	const char* ai_status = "pending";
	std::optional<std::string> user_note;
};

std::int64_t insert(db::Database& db, const NewMeal& meal);

//無ければ null
[[nodiscard]] portus::Json find(db::Database& db, double id);

struct Period {
	std::optional<std::string> from;
	std::optional<std::string> to;
};

//新しく食べた順
[[nodiscard]] portus::Json list(db::Database& db, const Period& period, double limit, double offset);
[[nodiscard]] std::int64_t count(db::Database& db, const Period& period);

//changes は { 列名: 値 }。空なら何もしない (updated_at も変えない)。列名は呼び出し側が書いたものだけを渡すこと (SQL に入る)
void update(db::Database& db, double id, const portus::Json& changes);

//解析か推定を待っている行を、待つのをやめた形にする。前の結果が残っていれば済み、無ければ失敗
void stop_waiting(db::Database& db, double id, const std::string& reason);

void remove(db::Database& db, double id);

//解析か推定の途中で終わった食事の行。古い順に最大 50 件
[[nodiscard]] portus::Json list_unanalyzed(db::Database& db);

}
