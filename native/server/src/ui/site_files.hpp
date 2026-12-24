// Domain: web-frontend
#pragma once
//画面のファイル。中身は要求のたびに読む (画面だけを置き換えても効く)
#include <filesystem>

#include <portus/log.hpp>

#include "http/route_table.hpp"

namespace memoria::server::ui {

//files_dir (実行ファイルのある所) の ui/assets/ を /ui/assets/ に、ui/site/ を / の直下に出す。
//ui/site/ は、番地を変えられないもの: Service Worker・ホーム画面に置くための manifest とアイコン
[[nodiscard]] http::Routes file_routes(const std::filesystem::path& files_dir, const portus::Logger& log);

}
