// Domain: web-frontend
#pragma once
//Markdown を画面の HTML にする (server/public/src/markdown-block.ts と shared/markdown.ts)。
//本文の中の HTML は、いつも文字として出す
#include <string_view>

#include "ui/markup.hpp"

namespace memoria::server::ui {

//見出し・表・箇条書き・引用・コードと、行の中の飾り
[[nodiscard]] Html markdown(std::string_view text);

//行の中の飾りだけ: **太字** *斜体* `コード` [文字](URL)
[[nodiscard]] Html markdown_line(std::string_view text);

}
