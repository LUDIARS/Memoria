// Domain: daily-briefing
#pragma once
//公開ページのロードマップを、公開の目標としてそのまま見せる (server/roadmap/public-goals.ts)
#include <filesystem>

#include <portus/json.hpp>

namespace memoria::server::roadmap {

//{ "goals": [...] }。元のファイルが無い・形が違うときは std::runtime_error (黙って空にしない)
[[nodiscard]] portus::Json load_public_goals(const std::filesystem::path& services_file);

}
