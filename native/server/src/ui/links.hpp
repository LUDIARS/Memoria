// Domain: web-frontend
#pragma once
//外から来た URL を、リンクと画像にする。http と https だけを通す (Markup の Link は、同じサイトの中のパスも通す)
#include <optional>
#include <string_view>

#include "ui/markup.hpp"

namespace memoria::server::ui {

//http(s) の番地なら Link。ほか (javascript:・data:・/ で始まるもの・空) は nullopt
[[nodiscard]] std::optional<Link> web_link(std::string_view url);

//別の窓で開くリンク。開けない URL なら、ただの文字
[[nodiscard]] Html outside_link(std::string_view url, std::string_view label);
//画像。開けない URL なら空
[[nodiscard]] Html outside_image(std::string_view url, std::string_view alternative);

}
