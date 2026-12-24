// Domain: hub-ai-article-sharing
#pragma once
//秘密の鍵・アクセストークン・メールアドレスの形をした文字の並び。どれも最初に見つかった場所を返す
#include <cstddef>
#include <optional>

#include "outbound_check/scan_text.hpp"

namespace memoria::server::outbound_check {

[[nodiscard]] std::optional<std::size_t> find_private_key(const ScanText& text);
//GitHub・OpenAI など (sk-)・AWS・Google の鍵と JWT
[[nodiscard]] std::optional<std::size_t> find_access_token(const ScanText& text);
[[nodiscard]] std::optional<std::size_t> find_email_address(const ScanText& text);

}
