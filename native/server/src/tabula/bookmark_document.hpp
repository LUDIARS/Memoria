// Domain: tabula-integration
#pragma once
#include <string>

#include <portus/json.hpp>

#include "tabula/client.hpp"

namespace memoria::server::tabula {

//保存したページをそのまま写す文書 (server/tabula/bookmark-document.ts)。bookmark はブックマークの行。HTML は文書に添えて残す
[[nodiscard]] Document bookmark_document(const portus::Json& bookmark, const std::string& html);

}
