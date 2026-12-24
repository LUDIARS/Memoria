// Domain: plugin-framework
#pragma once
//git の post-commit のフックから、活動の記録を作る
#include <optional>

#include <portus/json.hpp>

namespace memoria::mcp::hooks {

//いまのディレクトリの、いちばん新しい commit。git が無い・commit が無いなら nullopt
[[nodiscard]] std::optional<portus::Json> commit_event();

}
