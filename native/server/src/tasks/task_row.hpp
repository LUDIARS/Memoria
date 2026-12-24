// Domain: task-management
#pragma once
//Actio のタスクを、Memoria の API が返してきた形 (手元の表の行と同じキー) に直す
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::tasks {

//番号を振る (DB に書くことがある)。形の違うタスクは std::runtime_error
[[nodiscard]] portus::Json to_row(db::Database& db, const portus::Json& task);

//Memoria から Actio へ移したタスクか (元の番号を持っている)
[[nodiscard]] bool has_old_id(const portus::Json& task);

//画面の順: 状態 → 期日の早い順 (無いものは後ろ) → 作った日の新しい順 → 番号
void sort_rows(std::vector<portus::Json>& rows);

//a.localeCompare(b) と同じ向きの数。日付と時刻に出てくる文字 (英数字と - : . + 空白) だけを、JS と同じ順に並べる
[[nodiscard]] int compare_date_text(std::string_view a, std::string_view b);

}
