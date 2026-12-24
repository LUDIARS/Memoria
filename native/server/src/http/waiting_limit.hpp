// Domain: http-api
#pragma once
//外の相手や LLM の答えを、要求の糸の上で待つ経路の数を抑える。
//待つ要求で糸が埋まると、すぐ答えられる経路 (死活の確認も) まで順番待ちになる
#include <cstddef>
#include <span>
#include <string_view>

#include "http/route_table.hpp"

namespace memoria::server::http {

struct RouteName {
	std::string_view method;
	std::string_view path;		//表に書いたままの形
};

//names の経路を、全部合わせて同時に limit 件までにする。超えた要求には、待たせずに 503 を返す。
//表に無い名前は std::logic_error (経路の名前を変えたのに、ここだけ残ったとき)
[[nodiscard]] Routes limit_waiting(Routes routes, std::span<const RouteName> names, std::size_t limit);

}
