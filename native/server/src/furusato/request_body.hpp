// Domain: furusato-gifts
#pragma once
//画面と拡張から届く本文の読み方
#include <stdexcept>

#include <portus/http.hpp>

namespace memoria::server::furusato {

//null の本文。経路 (route.hpp) が 400 にする
class NullBody : public std::runtime_error {
public:
	NullBody() : std::runtime_error("本文は JSON のオブジェクトで送ってください") {}
};

//読めない本文は空のオブジェクト。null なら NullBody
[[nodiscard]] portus::Json read_body(const portus::RequestContext& ctx);

//body の key が、欲しい型のときだけその値。違えば null
[[nodiscard]] portus::Json text_or_null(const portus::Json& body, const char* key);
//Math.round した数
[[nodiscard]] portus::Json rounded_or_null(const portus::Json& body, const char* key);

//{"ok": false, "error": message}
[[nodiscard]] portus::Reply refusal(const char* message, int status);

}
