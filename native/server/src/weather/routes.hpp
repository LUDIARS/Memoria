// Domain: environment-sensing
#pragma once
//天気の経路 (/api/weather)
#include "chains/ledger.hpp"
#include "http/route_table.hpp"
#include "weather/briefing_maker.hpp"
#include "weather/deps.hpp"

namespace memoria::server::weather {

//天気のカード: 1 つの予報を取り、残しておく
[[nodiscard]] http::Routes forecast_routes(const WeatherDeps& deps);
//いくつもの予報の突き合わせ・調べる場所・今日の雨のまとめ・使う相手の設定
[[nodiscard]] http::Routes ensemble_routes(const WeatherDeps& deps, BriefingMaker& briefings, chains::Ledger& ledger);

}
