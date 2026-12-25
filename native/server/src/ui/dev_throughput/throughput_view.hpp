// Domain: web-frontend
#pragma once
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::throughput_screen {

inline constexpr const char* kPath = "/ui/worklog/throughput";

//日ごとのマージ・コミット・足したコードの行数。collected は /api/dev-throughput の応答。
//started_after は「今すぐ集計」を押したときの前の集計の時刻で、それより新しい集計が終わるまで取り直す
[[nodiscard]] Html throughput_view(const Visit& visit, const portus::Json& collected, const std::string& started_after);

}
