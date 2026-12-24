// Domain: web-frontend
#pragma once
//傾向の札と、数の読み方
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::trend_screen {

//note は題の下の説明。空なら出さない
[[nodiscard]] Html card(std::string_view title, std::string_view note, const Html& body);

// /api/trends/<name>?days=<days> の items
[[nodiscard]] portus::Json trend_items(const Visit& visit, const char* name, const std::string& days);

//日ごとの値の、グラフに書く日付 ("2026-03-07" → "03-07")
[[nodiscard]] std::string month_and_day(const portus::Json& day);

}
