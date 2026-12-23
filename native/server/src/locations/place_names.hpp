#pragma once
//場所の名前を調べる処理への口。中身 (server/lib/place-resolver.ts) は B6 で入れる
#include <functional>

#include <portus/json.hpp>

namespace memoria::server::locations {

struct PlaceNames {
	//まだ調べていない点を新しい順に limit 件、1 件ごとに step_ms ずつ空けて調べる。終わるまで戻らない。
	//{ processed, ok, failed }。1 件ごとの知らせは LiveFeed::publish_place で流す
	std::function<portus::Json(double limit, double step_ms)> resolve_batch;
	//最近の失敗。{ recent_errors: [...] }
	std::function<portus::Json()> recent_errors;
};

[[nodiscard]] PlaceNames not_ported_place_names();

}
