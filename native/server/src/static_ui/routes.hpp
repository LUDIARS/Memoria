#pragma once
#include <filesystem>

#include "http/route_table.hpp"

namespace memoria::server::static_ui {

//public/ の画面のファイル。配るものは起動時に決まり、中身は要求のたびに読む (画面だけを作り直しても効く)
//  最後の行は、どの経路にも当たらなかった要求への 404 (ほかの層を通すために表へ載せる)
[[nodiscard]] http::Routes routes(const std::filesystem::path& public_dir);

}
