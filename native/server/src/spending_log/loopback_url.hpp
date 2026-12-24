// Domain: spending-log
#pragma once
//支出を送る・取りに行く相手は、この端末の中だけ
#include <string>

#include "net/web_url.hpp"

namespace memoria::server::spending_log {

struct LoopbackRefusals {
	const char* not_a_url;
	const char* not_http;
	const char* not_loopback;
};

//http(s) の、loopback のアドレスか localhost。違えば std::runtime_error
[[nodiscard]] net::WebUrl parse_loopback_url(const std::string& written, const LoopbackRefusals& refusals);

}
