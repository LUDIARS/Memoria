// Domain: web-frontend
#pragma once
//その日に見たページ・また開いたブックマーク・よく見たドメイン
#include <portus/http.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::worklog_screen {

[[nodiscard]] portus::Reply show_browsing(Visit& visit);
//見たドメインを辞書に入れて、分類を頼む
[[nodiscard]] portus::Reply register_domain(Visit& visit);

}
