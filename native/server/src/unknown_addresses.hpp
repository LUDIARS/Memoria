// Domain: service-runtime
#pragma once
#include "http/route_table.hpp"

namespace memoria::server {

//どの経路にも当たらなかった要求への 404。接続元の条件と失敗の記録を通すために、表のいちばん後ろへ載せる
[[nodiscard]] http::Routes unknown_address_routes();

}
