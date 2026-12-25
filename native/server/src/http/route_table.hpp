// Domain: http-api
#pragma once
//領域ごとの経路を 1 つの表にまとめる
#include <span>
#include <string_view>
#include <vector>

#include <portus/http.hpp>

#include "config.hpp"

namespace memoria::server::http {

using Routes = std::vector<portus::RouteDef>;

//表の 1 行を指す名前
struct RouteName {
	std::string_view method;
	std::string_view path;		//表に書いたままの形
};

//表に無い名前は std::logic_error (経路の名前を変えたのに、指す側だけ残ったとき)
[[nodiscard]] portus::RouteDef& route_named(Routes& routes, const RouteName& name);

void append(Routes& table, Routes routes);

//同じ端末からの要求だけを通し、応答を溜めさせない。
//Node 版では LLM 使用量の受け口より後ろに登録した全経路 (画面のファイルも) がこの条件を負う。前にあるものだけが負わない
[[nodiscard]] Routes same_machine_only(Routes routes);
//names の経路だけは、この端末のブラウザに入れた拡張機能にも、ブックマークの鍵を付けたときに開ける。
//表に無い名前は std::logic_error
[[nodiscard]] Routes same_machine_or_extension(Routes routes, std::span<const RouteName> names, const EnvLookup& env);
//通さなかったときの応答
[[nodiscard]] portus::Reply same_machine_refusal();

}
