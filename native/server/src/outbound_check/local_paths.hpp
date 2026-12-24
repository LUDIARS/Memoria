// Domain: hub-ai-article-sharing
#pragma once
//この PC の中の場所 (ファイルのパスと、自分自身の番地)。どれも最初に見つかった場所を返す
#include <cstddef>
#include <optional>

#include "outbound_check/scan_text.hpp"

namespace memoria::server::outbound_check {

//利用者の名前が入るパス (C:\Users\… や /home/…)
[[nodiscard]] std::optional<std::size_t> find_user_path(const ScanText& text);
//作業場所 (E:\Document\Ars)
[[nodiscard]] std::optional<std::size_t> find_workspace_path(const ScanText& text);
[[nodiscard]] std::optional<std::size_t> find_absolute_path(const ScanText& text);
//localhost・127.x.x.x・::1
[[nodiscard]] std::optional<std::size_t> find_local_endpoint(const ScanText& text);

}
