// Domain: browsing-history
#pragma once
//閲覧の記録の口 (server/routes/visit.ts のうち、訪問・ブラウザの拡張・作業ログのブラウジング)
//  Legatus が送り込む /api/visits/external と /stats は移さない (計画書の 7 章)
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::browsing {

struct RouteDeps {
	db::SharedDatabase& database;
	//その URL のブックマークがあれば、開いた回数に数えて番号を返す
	std::function<std::optional<std::int64_t>(db::Database&, const std::string& url)> open_bookmark;
	//URL の並びをまとめて保存した結果
	std::function<portus::Json(const portus::Json& urls)> save_urls;
	//まだ知らないドメイン・ページなら、調べる仕事を積む
	std::function<void(const std::string& url)> look_up_domain;
	std::function<void(const std::string& url)> look_up_page;
};

[[nodiscard]] http::Routes routes(RouteDeps deps);

}
