// Domain: furusato-gifts
#pragma once
//発送の時期になった返礼品を知らせる。1 回目は発送の予定が始まったとき、2 回目 (最後) は予定の終わりから 14 日たっても着いていないとき
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

#include "db/shared_database.hpp"

namespace memoria::server::furusato {

//利用者へ知らせる (Discord の #announce)。届けられなかったら false
using Announce = std::function<bool(const std::string& text)>;

//戻り値は知らせた数。届けられなかったものには印を付けず、次の回でもう一度知らせる
std::size_t announce_arrivals(db::SharedDatabase& database, const Announce& announce, std::int64_t now_ms);

}
