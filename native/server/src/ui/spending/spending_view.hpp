// Domain: web-frontend
#pragma once
//支出の画面に共通のもの
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::spending_screen {

inline constexpr const char* kTrendPath = "/ui/worklog/spending";

[[nodiscard]] std::string money(const portus::Json& amount, std::string_view currency);
[[nodiscard]] std::string shop_name(const portus::Json& name);

}
