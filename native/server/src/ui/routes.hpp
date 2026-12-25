// Domain: web-frontend
#pragma once
//画面の全部の経路。画面は /ui/ の下にあり、/ はそこへ案内する
#include <filesystem>
#include <memory>

#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "http/route_table.hpp"
#include "ui/api.hpp"

namespace memoria::server::ui {

//ledger は、表より長く生かす。files_dir は実行ファイルのある所。画面のファイルは、その下の ui/ から配る (site_files.hpp)
[[nodiscard]] http::Routes routes(std::shared_ptr<const Api> api, chains::Ledger& ledger, const std::filesystem::path& files_dir, const portus::Logger& log);

}
