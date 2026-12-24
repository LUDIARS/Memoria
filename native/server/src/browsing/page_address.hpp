// Domain: browsing-history
#pragma once
//閲覧した URL からホスト名などを取り出す
#include <optional>
#include <string>
#include <string_view>

namespace memoria::server::browsing {

//new URL(url).hostname.toLowerCase()。解釈できなければ nullopt。"file:" などでは空文字列
[[nodiscard]] std::optional<std::string> host_of(std::string_view url);

//パスの最初の区切り。"https://a.test/docs/x" → "docs"。無ければ空
[[nodiscard]] std::string first_path_segment(std::string_view url);

//この PC 自身の名前。ドメインの分類やページ情報の取得をしない相手
[[nodiscard]] bool is_this_machine(std::string_view host);

}
