#pragma once
//新しい画面 (/ui/*) の全部の経路。全部のタブが揃うまで、/ は前の画面のまま
#include <filesystem>
#include <memory>

#include <portus/log.hpp>

#include "http/route_table.hpp"
#include "ui/api.hpp"

namespace memoria::server::ui {

//files_dir は実行ファイルのある所。その下の ui/assets/ の CSS と JS を /ui/assets/ で配る
[[nodiscard]] http::Routes routes(std::shared_ptr<const Api> api, const std::filesystem::path& files_dir, const portus::Logger& log);

}
