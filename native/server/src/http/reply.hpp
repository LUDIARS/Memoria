// Domain: http-api
#pragma once
//Node 版 (Hono) と同じ見出しの応答を作る
#include <string>
#include <string_view>

#include <portus/http.hpp>

namespace memoria::server::http {

//c.json(data, status)。content-type は charset を付けない "application/json"
[[nodiscard]] portus::Reply json_reply(const portus::Json& data, int status = 200);
//{"error": message}
[[nodiscard]] portus::Reply error_reply(std::string_view message, int status);
//c.text(body, status)
[[nodiscard]] portus::Reply text_reply(std::string body, int status = 200);
//Hono の既定の 404 と 500
[[nodiscard]] portus::Reply not_found_reply();
[[nodiscard]] portus::Reply internal_error_reply();
//hono/body-limit の 413
[[nodiscard]] portus::Reply payload_too_large_reply();

//同じ名前の見出しがあれば置き換える。name は小文字
void set_header(portus::Reply& reply, std::string_view name, std::string value);

}
