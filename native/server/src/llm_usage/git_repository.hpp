// Domain: llm-observatory
#pragma once
//フォルダが入っている git のリポ (server/llm-usage/project-attribution.ts の repositoryRoot)
#include <optional>
#include <string>

namespace memoria::server::llm_usage {

//"/…"、"\…"、"C:\…" の形か。よその OS で書かれた道も絶対とみなす
[[nodiscard]] bool looks_absolute(const std::string& path);

//worktree なら、git 自身の目印 (commondir) を辿って本体のリポを返す。フォルダの名前からは推し量らない。
//もう無い・リポの外・読めないときは nullopt
[[nodiscard]] std::optional<std::string> repository_root(const std::string& path);

}
