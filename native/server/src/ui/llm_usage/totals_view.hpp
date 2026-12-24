// Domain: web-frontend
#pragma once
//今日・期間・全部の集計と、モデルとプロジェクトごとの表。dashboard は /api/llm-usage の応答
#include <portus/json.hpp>

#include "ui/llm_usage/llm_place.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui::llm_screen {

[[nodiscard]] Html today_panel(const portus::Json& dashboard);
[[nodiscard]] Html total_panel(const portus::Json& dashboard);
[[nodiscard]] Html period_panel(const portus::Json& period, const LlmPlace& place);
[[nodiscard]] Html projects_panel(const portus::Json& projects);

//プロジェクト 1 つ分の費用。料金が全部分からなければ、そう書く
[[nodiscard]] std::string project_cost(const portus::Json& project);
[[nodiscard]] std::string project_name(const portus::Json& project);

}
