// Domain: web-frontend
#pragma once
//画面と API の番地を組み立てる
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

namespace memoria::server::ui {

using QueryItem = std::pair<std::string_view, std::string_view>;

//path に、空でない値だけのクエリを付ける: address("/ui/x", { { "q", 言葉 }, { "sort", "" } }) → "/ui/x?q=…"
[[nodiscard]] std::string address(std::string path, std::initializer_list<QueryItem> query);

//番地のクエリの 1 つを置き換える (無ければ足す)。ほかはそのまま
[[nodiscard]] std::string with_query(std::string_view address, std::string_view name, std::string_view value);
//番地のクエリの 1 つを外す。消したものの詳細を、もう一度開きに行かないように使う
[[nodiscard]] std::string without_query(std::string_view address, std::string_view name);

//番地の区切り 1 つに入れる値 (encodeURIComponent)
[[nodiscard]] std::string path_part(std::string_view value);

//開いている画面 (Referer) が同じサイトの /ui/ の下なら、そのパスとクエリ。違えば空
[[nodiscard]] std::string ui_address_in(std::string_view referer, std::string_view host);

}
