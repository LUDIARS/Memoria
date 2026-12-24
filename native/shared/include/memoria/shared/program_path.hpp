// Domain: native-foundation
#pragma once
//動いている実行ファイルの場所
#include <filesystem>

namespace memoria::shared {

//分からなければ std::exception
[[nodiscard]] std::filesystem::path program_path();

}
