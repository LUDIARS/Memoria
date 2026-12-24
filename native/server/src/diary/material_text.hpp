// Domain: memo-and-diary
#pragma once
//1 日の集計 (aggregate_day の返す JSON) を、LLM への依頼文に載せる文にする
#include <string>

#include <portus/json.hpp>

namespace memoria::server::diary {

//"1h 5m"。0 以下は "0m"
[[nodiscard]] std::string duration_text(double minutes);

//" (09:30〜13:00)"。遊び始めと終わりが同じなら空
[[nodiscard]] std::string played_span(const portus::Json& game);

//それぞれ metrics の apps・games・gps などを受け取る。何も無ければ「記録なし」の文
[[nodiscard]] std::string apps_text(const portus::Json& apps);
[[nodiscard]] std::string games_text(const portus::Json& games);
[[nodiscard]] std::string gps_text(const portus::Json& gps);
[[nodiscard]] std::string downtimes_text(const portus::Json& downtimes);
[[nodiscard]] std::string calories_text(const portus::Json& balance);
//食事は合計なども使うので、集計の全体を受け取る
[[nodiscard]] std::string meals_text(const portus::Json& metrics);

}
