#pragma once
//この端末と利用者の名前、自分の実行ファイルの場所
#include <filesystem>
#include <string>

namespace memoria::mcp::hooks {

[[nodiscard]] std::string host_name();
//分からなければ空
[[nodiscard]] std::string user_name();
//分からなければ std::exception
[[nodiscard]] std::filesystem::path own_executable();

}
