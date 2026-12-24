// Domain: github-access
#pragma once
//GitHub の REST API への GET
#include <chrono>
#include <string>

#include <portus/net.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::github {

//GitHub の API の置き場所。MEMORIA_GITHUB_API_BASE が無ければ本物 (見比べの偽の相手や、社内の GitHub のため)
[[nodiscard]] std::string api_base(const EnvLookup& env);

struct ApiClient {
	std::string base;
	std::string token;			//空なら付けない
	std::string user_agent;
	runtime::StopFlag stop;
};

//path は "/repos/…?…"。名前の変わったリポは 301 で新しい場所を教えてくるので、同じ相手の中だけで従う (鍵を付けて送るため)。
//失敗と時間切れは std::exception、停止は portus::FetchCancelled
[[nodiscard]] portus::FetchResponse get(const ApiClient& client, const std::string& path, std::chrono::steady_clock::time_point deadline);

}
