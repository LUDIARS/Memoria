// Domain: memo-and-diary
#pragma once
//スマホの共有の受け口 GET /share (server/routes/misc.ts)。PWA の共有シートと、iOS のショートカットが呼ぶ
#include <functional>
#include <string>

#include "http/route_table.hpp"

namespace memoria::server::bookmarks {

//save_later は、返事を待たせずに裏で保存する
[[nodiscard]] http::Routes share_routes(std::function<void(std::string url)> save_later);

}
