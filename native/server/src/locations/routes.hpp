// Domain: location-and-presence
#pragma once
//位置の受信・一覧・圧縮・削除と、Tracks 画面の設定 (server/routes/location.ts)
//  Legatus が送り込む /api/legatus/location-summary は移さない (計画書の 7 章)
#include <memory>
#include <mutex>

#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "locations/inbox.hpp"
#include "locations/place_names.hpp"

namespace memoria::server::locations {

struct RouteDeps {
	db::SharedDatabase& database;
	Inbox& inbox;
	PlaceNames place_names;
	EnvLookup env;
	chains::Ledger& chains;
	std::shared_ptr<std::mutex> resolving = nullptr;		//場所の名前をまとめて調べている間、持つ (routes が作る)
};

[[nodiscard]] http::Routes routes(RouteDeps deps);

}
