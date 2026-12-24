// Domain: hub-ai-article-sharing
#pragma once
//memoria-server check-ai-notes [--db <memoria.db>] [--json]: 自動で書いた記事を外へ写してよいかの一覧を出す。DB は読むだけ
#include <string>
#include <vector>

namespace memoria::server::outbound_check {

//終了コード。引数・DB の失敗は std::exception
[[nodiscard]] int run_command(const std::vector<std::string>& args);

}
