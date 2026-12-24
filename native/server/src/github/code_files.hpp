// Domain: github-access
#pragma once
//「コードを書いた行数」に数えるファイルか。拡張子で選び、作られたもの・同梱の部品・ロックファイルの置き場は外す (server/shared/code-file-filter.ts)
#include <string_view>

namespace memoria::server::github {

[[nodiscard]] bool is_code_file(std::string_view path);

}
