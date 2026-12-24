// Domain: web-frontend
#pragma once
//はじめての案内の、1 枚ずつの中身
#include <cstddef>
#include <string>

#include "ui/markup.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::tutorial_screen {

inline constexpr const char* kPath = "/ui/tutorial";
inline constexpr std::size_t kStepCount = 6;

//いま作ったばかりの OwnTracks の鍵は、その応答の中だけに出す
[[nodiscard]] Html step_body(const Visit& visit, std::size_t step, const std::string& new_key);
//step は 1 から
[[nodiscard]] Html step_bar(std::size_t step);
[[nodiscard]] Html step_buttons(std::size_t step);

}
