// Domain: plugin-framework
#pragma once
//git の post-commit のフックを入れる (server/hooks/setup.mjs の代わり)
#include <string>
#include <vector>

namespace memoria::mcp::hooks {

//args は [--global | --repo <ディレクトリ> | --print] [--force]。終了コードを返す。ファイルと git の失敗は std::exception
[[nodiscard]] int install_git_hook(const std::vector<std::string>& args);

//フックのファイルの中身。git は、Windows でも自分の sh で動かす
[[nodiscard]] std::string post_commit_script(std::string program);

}
