// Domain: ai-hub
#pragma once
//AI ハブ (/api/ai/*): 自動で書いた記事・記事のネタ・助言
#include <functional>
#include <optional>
#include <string>

#include "ai_hub/advice.hpp"
#include "ai_hub/digest.hpp"
#include "config.hpp"
#include "http/route_table.hpp"

namespace memoria::server::ai_hub {

struct RouteDeps {
	DigestDeps digest;
	AdviceDeps advice;
	//記事を Tabula の文書にして、その返事 (note.id と url) を返す
	std::function<portus::Json(const portus::Json& article)> send_to_tabula;
	std::function<http::Routes(http::Routes routes)> guard_tabula;		//Tabula へ送る経路に掛ける条件
};

[[nodiscard]] http::Routes article_routes(const RouteDeps& deps);
//ネタと助言と、今すぐ作る経路
[[nodiscard]] http::Routes making_routes(const RouteDeps& deps);

}
