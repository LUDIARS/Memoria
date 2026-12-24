// Domain: http-api
#pragma once
//設定の画面に出す手引き
#include <optional>
#include <string_view>

#include <portus/json.hpp>

namespace memoria::server::settings {

//{ "docs": [{ "key", "title" }] }
[[nodiscard]] portus::Json setup_doc_list();
//{ "key", "title", "body" }。無ければ nullopt
[[nodiscard]] std::optional<portus::Json> setup_doc(std::string_view key);

}
