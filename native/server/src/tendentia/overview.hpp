// Domain: tendentia-link
#pragma once
//トレンドの集積サービス Tendentia の一覧から、画面に出す要点だけを写す (server/tendentia-link/summary.ts)
#include <portus/json.hpp>

namespace memoria::server::tendentia {

//overview は Tendentia の応答。形の違う項目は捨てる。オブジェクトでなければ std::runtime_error
[[nodiscard]] portus::Json summarize_overview(const portus::Json& overview);

}
