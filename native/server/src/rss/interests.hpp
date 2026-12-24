// Domain: feed-ingestion
#pragma once
//記事を選ぶ基準にする「興味テーマ」の行 (server/rss/store.ts の interests の分)
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::rss {

struct Interest {
	std::string label;
	std::string prompt;
	double weight = 1;		//このテーマに合った記事の点に掛ける
};

[[nodiscard]] portus::Json list_interests(db::Database& db);
[[nodiscard]] std::vector<Interest> enabled_interests(db::Database& db);
double add_interest(db::Database& db, const Interest& interest);

//無いものは変えない
struct InterestPatch {
	std::optional<std::string> label;
	std::optional<std::string> prompt;
	std::optional<double> weight;
	std::optional<bool> enabled;
};
void update_interest(db::Database& db, double id, const InterestPatch& patch);
bool remove_interest(db::Database& db, double id);

}
