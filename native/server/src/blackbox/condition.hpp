// Domain: concordia-integration
#pragma once
//判断ルールの条件 (Lapilli packages/blackbox の condition.ts)。{"op":"cmp","feature":"peakPop","cmp":">=","value":60} のような JSON の木
#include <string>

#include <portus/json.hpp>

namespace memoria::server::blackbox {

//条件が成り立つか。features に無い名前と、型の合わない比べ方は偽
[[nodiscard]] bool evaluate(const portus::Json& condition, const portus::Json& features);

//画面や LLM から来た条件を確かめ、決まった項目だけを決まった順に並べたものを返す。形が違えば std::runtime_error
[[nodiscard]] portus::Json checked_condition(const portus::Json* value);

//人が読む短い文。"peakAgreement >= 0.6 かつ month == 6"
[[nodiscard]] std::string describe_condition(const portus::Json& condition);

}
