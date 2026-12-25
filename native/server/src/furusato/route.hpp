// Domain: furusato-gifts
#pragma once
#include <portus/http.hpp>

#include "furusato/gift_app.hpp"

namespace memoria::server::furusato {

using Handler = portus::Reply (*)(const GiftAppDeps& deps, const portus::RequestContext& ctx);

//handler を呼ぶ経路。本文が JSON の null なら 400
[[nodiscard]] portus::RouteDef route(const GiftAppDeps& deps, const char* method, const char* path, Handler handler);

}
