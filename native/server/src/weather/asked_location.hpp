// Domain: environment-sensing
#pragma once
//天気を調べる場所を、要求と設定と位置の記録から決める
#include <optional>

#include <portus/http.hpp>

#include "db/shared_database.hpp"
#include "geo/distance.hpp"

namespace memoria::server::weather {

//機能が切ってあるときの応答。入れてあれば nullopt
[[nodiscard]] std::optional<portus::Reply> refuse_when_disabled(db::SharedDatabase& database);

//?lat= と ?lon=。数でなければ nullopt。Node 版と同じく、書いていない項目は 0 と読む
[[nodiscard]] std::optional<geo::Point> location_query(const portus::RequestContext& ctx);

struct AskedLocation {
	geo::Point at;
	const char* source;		//"query" "fixed" "gps"
};
//?lat= と ?lon=、設定で決めた場所、いちばん新しい位置の記録の順
[[nodiscard]] std::optional<AskedLocation> asked_location(db::SharedDatabase& database, const portus::RequestContext& ctx);

}
