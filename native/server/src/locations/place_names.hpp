// Domain: location-and-presence
#pragma once
//場所の名前を調べる処理への口。中身は place_names/resolver.hpp で、app.cpp がつなぐ
#include <functional>

#include <portus/json.hpp>

namespace memoria::server::locations {

struct PlaceNames {
	//まだ調べていない点を新しい順に limit 件、1 件ごとに step_ms ずつ空けて調べる。終わるまで戻らない。
	//{ processed, ok, failed }
	std::function<portus::Json(double limit, double step_ms)> resolve_batch;
	//最近の失敗。{ recent_errors: [...] }
	std::function<portus::Json()> recent_errors;
};

}
