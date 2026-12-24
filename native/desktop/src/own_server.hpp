// Domain: plugin-framework
#pragma once
//本体 (memoria-server) への問い合わせ。相手は同じ PC の 127.0.0.1 だけ
#include <chrono>
#include <functional>
#include <optional>
#include <string>

#include <portus/net.hpp>

#include "wifi/report.hpp"

namespace memoria::desktop {

//本体が答えるか。中身は見ない (500 番台でなければ動いている)。Electron 版と同じ /api/queue を、0.8 秒まで待つ
[[nodiscard]] bool server_answers(int port, const portus::FetchCancelFlag& cancel);

//答えるまで繰り返す。pause は少し休む口で、もう待たないなら false を返す
[[nodiscard]] bool wait_until_answers(std::chrono::milliseconds limit, const std::function<bool()>& answers, const std::function<bool(std::chrono::milliseconds)>& pause);

//いまの WiFi の名前で、作業場所へのチェックインを頼む。戻り値は当てはまった場所の名前
//  WiFi に繋がっていないとき・当てはまる場所が無いときは nullopt。通信の失敗は std::exception
[[nodiscard]] std::optional<std::string> check_in_by_wifi(int port, const std::optional<server::wifi::Wifi>& wifi, const portus::FetchCancelFlag& cancel);

}
