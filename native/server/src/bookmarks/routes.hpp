// Domain: memo-and-diary
#pragma once
//ブックマークの口 (server/routes/bookmark.ts)
#include <functional>
#include <string>

#include "bookmarks/html_files.hpp"
#include "bookmarks/saver.hpp"
#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"

namespace memoria::server::bookmarks {

struct RouteDeps {
	db::SharedDatabase& database;
	const HtmlFiles& files;
	SummaryQueue summaries;
	PageFetcher fetch_page;
	chains::Ledger& chains;
	//チェーンで頼まれた要約を、列に積む
	std::function<void(double id, const chains::WorkPtr& work)> enqueue_summary;
	//ブラウザの拡張が送ってきた HTML から、リンクカードの材料を覚える。失敗しても保存は成功とする
	std::function<void(const std::string& url, const std::string& title, const std::string& html)> remember_page;
	//そのブックマークから作った、いちばん新しいワードクラウド。無ければ null
	std::function<portus::Json(db::Database&, double id)> latest_word_cloud;
	EnvLookup env;
};

[[nodiscard]] http::Routes routes(RouteDeps deps);

}
