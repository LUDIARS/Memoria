// Domain: environment-sensing
#pragma once
//天気を教えてくれる相手 (決まった 4 つ) への要求
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <portus/http_message.hpp>
#include <portus/json.hpp>

#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::weather {

enum class Provider { open_meteo, metno, openweathermap, weatherapi };

//相手の番地。環境変数 (MEMORIA_OPEN_METEO_BASE など) があればそちら (見比べの偽の相手のため)
[[nodiscard]] std::string provider_base(Provider provider, const EnvLookup& env);

//new URLSearchParams(fields).toString()
[[nodiscard]] std::string form_encoded(const std::vector<std::pair<std::string_view, std::string>>& fields);

//GET して JSON を読む。失敗の文は "<name>: 503 Service Unavailable" の形
[[nodiscard]] portus::Json ask_provider(const std::string& name, const std::string& url, const portus::HeaderList& headers, const runtime::StopFlag& stop);

}
