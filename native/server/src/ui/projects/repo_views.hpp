// Domain: web-frontend
#pragma once
//見ている GitHub のリポの、一覧と 1 つの詳細
#include <string>

#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::project_screen {

inline constexpr const char* kPath = "/ui/database/projects";

[[nodiscard]] std::string opened_address(const std::string& id);

//listed は /api/repos の応答
[[nodiscard]] Html list_view(const portus::Json& listed);

//items は開いている PR と Issue。commits は commits_waiting か commits_view
[[nodiscard]] Html detail_view(const portus::Json& repo, const portus::Json& items, const Html& commits);
//GitHub に聞くので、開いたあとに取りに行く
[[nodiscard]] Html commits_waiting(const std::string& id);
//answer は /api/repos/{id}/commits の応答
[[nodiscard]] Html commits_view(const portus::Json& answer);

}
