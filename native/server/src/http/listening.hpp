// Domain: service-runtime
#pragma once
//本体の待ち受け: どのアドレスで待つか (MEMORIA_LISTEN_ADDRESS)
#include <string>

#include <portus/http.hpp>
#include <portus/log.hpp>

namespace memoria::server::http {

//address が空なら、Node の listen(port) と同じ: IPv6 と IPv4 の両方で待ち、IPv6 の無い環境では IPv4 だけにする。
//空でなければ、そのアドレスだけで待つ。待てなければ、ほかのアドレスには替えずに std::runtime_error。答えは番号
int listen(portus::HttpServer& http, int port, const std::string& address, const portus::Logger& log);

//記録に出す、この PC から開くときの番地
[[nodiscard]] std::string listening_url(int port, const std::string& address);

}
