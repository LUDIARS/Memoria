// Domain: web-frontend
#pragma once
//期間の支出の傾向と、手元の LLM の助言
#include <portus/http.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::spending_screen {

[[nodiscard]] portus::Reply show_trend(Visit& visit);
//Quaestor から取り込む
[[nodiscard]] portus::Reply fetch_records(Visit& visit);
//支出の記録を、手元の LLM に渡してよいか
[[nodiscard]] portus::Reply change_consent(Visit& visit);
[[nodiscard]] portus::Reply ask_advice(Visit& visit);

}
