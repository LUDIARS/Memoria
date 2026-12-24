// Domain: web-frontend
#pragma once
//記事やネタの元になった記録 (コミット・プロンプトなど) の印
#include <portus/json.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui::ai_screen {

//sources は API の source_refs ([{ kind, ref, repo }])
[[nodiscard]] Html source_badges(const portus::Json& sources);

}
