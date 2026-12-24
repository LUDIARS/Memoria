// Domain: spending-log
#pragma once
//消費の傾向の集計 (server/spending-log/analytics.ts)。LLM は使わず、同じ記録からはいつも同じ値になる
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "spending_log/range_query.hpp"

namespace memoria::server::spending_log {

//records は contract.hpp の形の配列。その通貨の分だけを数える
[[nodiscard]] portus::Json analyze(const portus::Json& records, const std::string& currency, const DateRange& range);

//分類と支払い方の、画面に出す名前。payment は { kind, label }
[[nodiscard]] std::string category_label(const std::string& category);
[[nodiscard]] std::string payment_label(const portus::Json& payment);

//記録の多い通貨から順に
[[nodiscard]] std::vector<std::string> list_currencies(const portus::Json& records);

}
