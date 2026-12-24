// Domain: web-frontend
#pragma once
//傾向のうち、保存したものと見たもの
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::trend_screen {

//days は "7"・"30" など
[[nodiscard]] Html timeline_card(const Visit& visit, const std::string& days);
[[nodiscard]] Html categories_card(const Visit& visit, const std::string& days);
[[nodiscard]] Html category_changes_card(const Visit& visit);
[[nodiscard]] Html keywords_card(const Visit& visit, const std::string& days);
[[nodiscard]] Html domains_card(const Visit& visit, const std::string& days);
[[nodiscard]] Html visited_domains_card(const Visit& visit, const std::string& days);

}
