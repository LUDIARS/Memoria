// Domain: http-api
#pragma once
//領域ごとの経路を 1 つの表にまとめる
#include <vector>

#include <portus/http.hpp>

namespace memoria::server::http {

using Routes = std::vector<portus::RouteDef>;

void append(Routes& table, Routes routes);

//同じ端末からの要求だけを通し、応答を溜めさせない。
//Node 版では LLM 使用量の受け口より後ろに登録した全経路 (画面のファイルも) がこの条件を負う。前にあるものだけが負わない
[[nodiscard]] Routes same_machine_only(Routes routes);
//通さなかったときの応答
[[nodiscard]] portus::Reply same_machine_refusal();

}
