// Domain: hub-ai-article-sharing
#pragma once
//環境変数と、自分の PC に固有の話。どれも最初に見つかった場所を返す
#include <cstddef>
#include <optional>

#include "outbound_check/scan_text.hpp"

namespace memoria::server::outbound_check {

//環境変数の読み方 (process.env・.env・%NAME% など) と、その話
[[nodiscard]] std::optional<std::size_t> find_environment_access(const ScanText& text);
//よく知られた環境変数の名前 (HOME・APPDATA など)
[[nodiscard]] std::optional<std::size_t> find_environment_name(const ScanText& text);
//「手元のPC」のような、自分の環境だけの話
[[nodiscard]] std::optional<std::size_t> find_personal_environment(const ScanText& text);

}
