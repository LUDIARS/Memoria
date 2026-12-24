// Domain: web-frontend
#pragma once
//記録の種類と番号から、それを開く画面の番地 (辞書のつながり・全体検索の引用)
#include <string>
#include <string_view>

namespace memoria::server::ui {

//kind は API の言い方: bookmark・dig・cloud・dictionary。開く画面が無い種類なら空
[[nodiscard]] std::string record_address(std::string_view kind, std::string_view id);

}
