// Domain: furusato-gifts
#pragma once
//ふるさと納税の口 (/plugins/furusato-nozei/…)。Chrome 拡張は、ここの /api/bookmarks へ直接送ってくる
#include "furusato/gift_app.hpp"

namespace memoria::server::furusato {

inline constexpr const char* kBasePath = "/plugins/furusato-nozei";

//前の画面の番地。新しい画面 (ui/gifts/) へ移す
[[nodiscard]] http::Routes page_routes();
//設定・試算・その年のまとめ・AI の提案
[[nodiscard]] http::Routes planning_routes(const GiftAppDeps& deps);
[[nodiscard]] http::Routes gift_routes(const GiftAppDeps& deps);
[[nodiscard]] http::Routes bookmark_routes(const GiftAppDeps& deps);

}
