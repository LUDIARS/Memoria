// Domain: tabula-integration
#pragma once
#include <portus/json.hpp>

#include "tabula/client.hpp"

namespace memoria::server::tabula {

//自動で書いた記事 (ai_articles の行) を写す文書
[[nodiscard]] Document article_document(const portus::Json& article);

}
