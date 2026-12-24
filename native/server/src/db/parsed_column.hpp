// Domain: persistence
#pragma once
//文字列の列に入れてある JSON を読む
#include <portus/json.hpp>

namespace memoria::server::db {

//text ? JSON.parse(text) : null。読めない中身も null
[[nodiscard]] portus::Json parsed_or_null(const portus::Json& text);

}
