// Domain: native-foundation
#pragma once
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>

namespace memoria::shared {

//ファイル全体を読む。開けない・途中で失敗した・max_bytes を超えるときは nullopt
[[nodiscard]] std::optional<std::string> read_file(const std::filesystem::path& path, std::size_t max_bytes);

}
