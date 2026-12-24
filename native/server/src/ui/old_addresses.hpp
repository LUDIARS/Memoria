// Domain: web-frontend
#pragma once
//前の画面の番地 (/?tab=…) から、新しい画面の番地へ。
//知らせ (WebPush) の url と、すでに届いて端末に残っている知らせは、Node 版と同じこの形のまま
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui {

//"/" を開いたときに出す画面。?tab= が無いか、知らないタブなら最初の画面
[[nodiscard]] std::string screen_for_old_address(const Visit& visit);

}
