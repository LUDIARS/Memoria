// Domain: web-frontend
#pragma once
//1 日の材料のうち、体のこと: 食事・カロリー・移動と滞在
#include <string>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

[[nodiscard]] Html health_view(const Visit& visit, const std::string& date, const portus::Json& metrics);

}
