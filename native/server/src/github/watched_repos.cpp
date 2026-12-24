// Domain: github-access
#include "github/watched_repos.hpp"

namespace memoria::server::github {

std::vector<std::string> watched_repos(db::Database& db) {
	std::vector<std::string> repos;
	db.prepare("SELECT owner, name FROM repo_watch WHERE provider = 'github' ORDER BY sort_order ASC, id ASC")
		.for_each([&](const auto& row) { repos.push_back(row.column_text(0) + "/" + row.column_text(1)); });
	return repos;
}

}
