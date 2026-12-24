// Domain: plugin-framework
#pragma once
//memoria-desktop --smoke: 窓を出さずに、本体を起こし、WebView2 で本物の画面を開き、window.memoria が使えることを確かめて終わる
#include <portus/log.hpp>

namespace memoria::desktop {

//終了コード。全部が思ったとおりなら 0、1 つでも違えば理由を記録して 1
//  空いている番号と一時フォルダを使い、利用者の設定・DB・.env.secrets・自動起動の登録には触らない
[[nodiscard]] int run_smoke(portus::Logger& log);

}
