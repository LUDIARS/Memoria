#pragma once
//すべての要求に掛かる層。並びは server/index.ts と同じ (外側から: 失敗の記録・守りの見出し・CORS)。
//アクセスログは Portus が 1 要求 1 行で書く
#include <string_view>

#include <portus/http.hpp>

namespace memoria::server::http {

//クリックジャッキングなどを防ぐ見出し。hono/secure-headers の既定と同じ (COOP・COEP・CORP は付けない)
[[nodiscard]] portus::Reply security_headers(portus::RequestContext& ctx, const portus::Next& next);

//表に無いメソッドの要求など、層を通らない応答に同じ見出しを付ける
void add_security_headers(portus::Reply& reply);
void add_api_cors(portus::Reply& reply, std::string_view path);

//"/api/" の下だけ、どの出所からも読めるようにする。preflight はここで答える
[[nodiscard]] portus::Reply api_cors(portus::RequestContext& ctx, const portus::Next& next);

//いちばん内側。ハンドラの例外をログに残して 500 に、本体が終わるための打ち切りは 503 にする (外側の層が普通の応答と同じに扱えるように)
[[nodiscard]] portus::Reply exceptions_to_500(portus::RequestContext& ctx, const portus::Next& next);

}
