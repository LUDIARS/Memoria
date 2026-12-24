// Domain: code-volume
#pragma once
//memoria-server code-volume --months 2025-09,2026-09 --author <名前> …: GitHub の本人のコミットから、月ごとの変更行数を集計する (server/scripts/code-volume.ts)
#include <string>
#include <vector>

#include "config.hpp"

namespace memoria::server::code_volume {

//終了コード。引数・通信・ファイルの失敗は std::exception
[[nodiscard]] int run_command(const std::vector<std::string>& args, const EnvLookup& env);

}
