// Domain: public-web-access
#pragma once
//決まった相手 (Google の地図や駅の一覧など) の API への 1 往復。利用者や外から来た URL には使わない (public_fetch.hpp を使う)
#include <cstddef>
#include <optional>
#include <string>

#include <portus/http_message.hpp>
#include <portus/json.hpp>
#include <portus/net.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::net {

//相手の置き場所。環境変数 name があればそちら (見比べの偽の相手のため)。終わりの / は落とす
[[nodiscard]] std::string service_base(const EnvLookup& env, const char* name, const char* official);

struct ServiceCall {
	std::string url;
	portus::HeaderList headers;
	std::optional<portus::Json> body;		//あれば JSON を POST する
	int timeout_ms = 10'000;
	std::size_t max_answer_bytes = 4 * 1024 * 1024;
};

//転送には従わない (鍵を別の相手へ送らないため)。停止は runtime::Stopped、通信の失敗は std::exception。文に URL は入らない
[[nodiscard]] portus::FetchResponse call_service(const ServiceCall& call, const runtime::StopFlag& stop);
//await res.json()
[[nodiscard]] portus::Json service_json(const portus::FetchResponse& response);

}
