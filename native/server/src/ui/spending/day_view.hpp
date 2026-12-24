// Domain: web-frontend
#pragma once
//1 日の支出: レシートと、クレカなどの明細
#include <portus/http.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::spending_screen {

[[nodiscard]] portus::Reply show_receipts(Visit& visit);
[[nodiscard]] portus::Reply show_transactions(Visit& visit);

}
