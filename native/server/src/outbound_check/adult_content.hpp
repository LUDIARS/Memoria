// Domain: hub-ai-article-sharing
#pragma once
//教育機関向けの公開先へは写さない、はっきりした成人向けの表現を探す (server/shared/r18-content.ts)
#include <string_view>
#include <vector>

#include "outbound_check/scan_text.hpp"

namespace memoria::server::outbound_check {

namespace rules {

inline constexpr std::string_view kExplicitAdultContent = "explicit-adult-content";

}

//欄ごとに、最初の 1 か所
[[nodiscard]] std::vector<Finding> find_adult_content(const Fields& fields);

}
