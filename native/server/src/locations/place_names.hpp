// Domain: location-and-presence
#pragma once
//場所の名前を調べる処理への口。中身は place_names/resolver.hpp で、app.cpp がつなぐ
#include <cstddef>
#include <functional>
#include <span>
#include <vector>

#include <portus/json.hpp>

#include "place_names/store.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::locations {

struct PlaceNames {
	//まだ調べていない点を、新しい順に limit 件
	std::function<std::vector<place_names::Fix>(double limit)> unresolved;
	//渡した点を順に、1 件ごとに step_ms ずつ空けて調べる。終わるまで戻らない。戻り値は、名前の分からなかった数
	std::function<std::size_t(std::span<const place_names::Fix> fixes, double step_ms, const runtime::StopFlag& stop)> resolve;
	//最近の失敗。{ recent_errors: [...] }
	std::function<portus::Json()> recent_errors;
};

}
