// Domain: public-web-access
#pragma once
//応答の見出しか、本文の初めに書かれた文字コードの名前を読む
#include <string>
#include <string_view>

namespace memoria::server::net {

//見出しの charset、<meta … charset=>、<?xml … encoding=""> の順。どれも無ければ "utf-8"。小文字で返す
[[nodiscard]] std::string declared_charset(std::string_view content_type, std::string_view body);

}
