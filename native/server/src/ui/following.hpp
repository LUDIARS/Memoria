// Domain: web-frontend
#pragma once
//裏の仕事の終わりを待つ場所の印。画面は、仕事の続きを WebSocket で受けたときに取り直す (ui.js の data-chain)。
//つながらない間と、チェーンの無い仕事を待つ間は、秒数ごとに取り直す (data-refresh)
#include <string>
#include <string_view>

#include "ui/visit.hpp"

namespace memoria::server::ui {

//2 つとも属性にそのまま入れる: data-refresh="{}" data-chain="{}"。待っていなければ、どちらも空
struct Following {
	std::string seconds = {};
	std::string chains = {};		//「<chain>/<call>」。いくつかあれば空白で区切る
};

//root の操作で動いている仕事を見る番号。動いていなければ空。target は、その操作の対象か、結果を書く行の番号。空なら、その組のいちばん新しい仕事
[[nodiscard]] std::string running_chain(const Visit& visit, std::string_view root, std::string_view target);

//is_waiting のときだけ、仕事を探して印を作る
[[nodiscard]] Following follow(const Visit& visit, bool is_waiting, std::string_view root, std::string_view target, std::string_view seconds);

}
