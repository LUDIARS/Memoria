// Domain: web-frontend
#pragma once
//食事の一覧と、1 枚の札
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::meal_screen {

inline constexpr const char* kPath = "/ui/meals";

//手で直した内容。無ければ AI の答えか、登録したときの内容
[[nodiscard]] std::string description_of(const portus::Json& meal);
//手で直したカロリー。無ければ AI の答え。どちらも無ければ null
[[nodiscard]] portus::Json calories_of(const portus::Json& meal);
//後から足した品。読めなければ空の並び
[[nodiscard]] portus::Json additions_of(const portus::Json& meal);

[[nodiscard]] Html meal_card(const portus::Json& meal);
//date は 1 日だけ見るときの日付。空なら全部
[[nodiscard]] Html meal_list(const Visit& visit, std::string_view date, std::size_t offset);

}
