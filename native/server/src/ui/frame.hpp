// Domain: web-frontend
#pragma once
//画面のまわりの骨組み: 見出し・タブ・ヘルプ・通知の帯・読み込んでよいものの決まり (CSP)
#include <portus/http.hpp>

#include "ui/markup.hpp"
#include "ui/page.hpp"

namespace memoria::server::ui {

class Visit;

[[nodiscard]] portus::Reply framed(const Visit& visit, const Page& page);

//見出しの「作業中 3」。動いている仕事が無ければ隠れている
[[nodiscard]] Html activity_badge(const Visit& visit);

}
