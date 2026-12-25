// Domain: word-clouds
#pragma once
//ワードクラウドの経路 (server/routes/dict.ts の /api/wordcloud* と /api/bookmarks/:id/wordcloud)
#include <functional>
#include <string>

#include <portus/json.hpp>

#include "http/route_table.hpp"
#include "word_clouds/cloud_jobs.hpp"
#include "word_clouds/related_pages.hpp"

namespace memoria::server::word_clouds {

struct RouteDeps {
	CloudDeps clouds;
	SourceReader sources;
	//ブックマークの、保存したページの本文。無ければ空
	std::function<std::string(const portus::Json& bookmark)> page_text;
};

[[nodiscard]] http::Routes routes(RouteDeps deps);

}
