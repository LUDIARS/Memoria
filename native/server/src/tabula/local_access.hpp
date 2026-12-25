// Domain: tabula-integration
#pragma once
//Tabula を使う経路の条件と、応答の url の直し方 (server/tabula/local-access.ts と browser-response.ts)
#include "config.hpp"
#include "http/route_table.hpp"

namespace memoria::server::tabula {

//同じ端末の Tabula を使う設定なら、同じ端末の同じ画面からの要求と、ブックマークの鍵を付けた拡張機能だけを通す
//  (拡張機能がここまで届くのは、app.cpp が拡張機能にも開けた経路だけ)
[[nodiscard]] http::Routes local_only(const EnvLookup& env, http::Routes routes);
//local_only に加えて、応答の url が Memoria の中のパス (/tabula/…) なら、開いている画面の番地を付けた URL に直す
[[nodiscard]] http::Routes local_only_with_links(const EnvLookup& env, http::Routes routes);

}
