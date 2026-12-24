#pragma once
//リポの画面の中で使う、短い言い換え
#include <cstdint>
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::project_screen {

//"3時間前"。無ければ「—」、読めなければ元の文字、先の時刻なら日時
[[nodiscard]] std::string ago(const portus::Json& time, std::int64_t now_ms);

//CI の結果の印。まだ 1 度も動いていなければ空
[[nodiscard]] Html ci_badge(const portus::Json& repo, std::int64_t now_ms);

}
