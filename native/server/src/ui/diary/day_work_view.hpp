// Domain: web-frontend
#pragma once
//1 日の材料のうち、した仕事: 仕事中の時間・GitHub のコミット・開発活動の記録
#include <cstddef>
#include <string>

#include <portus/json.hpp>

#include "ui/diary/diary_place.hpp"
#include "ui/diary/writing_state.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

inline constexpr std::size_t kActivityPageSize = 100;

//entry は /api/diary/{date} の返事
[[nodiscard]] Html work_view(const Visit& visit, const DiaryPlace& place, const portus::Json& entry, const WritingState& state);
//コミットの数。日記を書いている間に集まるので、書いている所と一緒に取り直す
[[nodiscard]] Html commits_part(const DiaryPlace& place, const portus::Json& entry, const WritingState& state);
//活動の記録。新しい順。続きの分も同じ形で出す
[[nodiscard]] Html activity_list(const std::string& date, const portus::Json& items, std::size_t offset, std::size_t total);

//リポごとのコミットの数の一覧 (週報でも使う)
[[nodiscard]] Html commit_rows(const portus::Json& repos);

}
