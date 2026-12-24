// Domain: web-frontend
#pragma once
//契約の残りの推移のグラフ (SVG)。横は時刻、縦は残り 0〜100%
#include <cstdint>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::llm_screen {

struct ChartRange {
	std::int64_t from = 0;		//秒
	std::int64_t to = 0;
};

//points は古い順。used_key は使った割合の項目、reset_key は枠が戻る時刻の項目
[[nodiscard]] Html remaining_chart(const std::vector<portus::Json>& points, std::string_view label, const char* used_key, const char* reset_key, const ChartRange& range);

}
