// Domain: web-frontend
#pragma once
//軌跡の画面のうち、位置を送ってくる端末・この PC の接続・受け口の鍵
#include <string>

#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::track_screen {

[[nodiscard]] Html gps_source(const Visit& visit);
//WiFi と有線。調べるのに時間が掛かるので、開いたあとに取りに行く
[[nodiscard]] Html connection_to_load();
[[nodiscard]] Html connection(const Visit& visit);
//made は、いま作った鍵。空でなければ、この 1 度だけ全体を出す
[[nodiscard]] Html ingest_key(const Visit& visit, const std::string& made);

}
