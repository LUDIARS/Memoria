// Domain: ai-hub
#pragma once
//記事のネタの行 (ai_article_seeds)。返す行の source_refs は、JSON を読んだ配列
#include <cstdint>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::ai_hub {

struct NewSeed {
	std::string title;
	std::string summary;		//なぜ記事になるか
	std::string angle;			//どう書くか
	portus::Json source_refs = portus::Json::array();
	std::string for_date;
};
std::int64_t add_seed(db::Database& db, const NewSeed& seed);

//無ければ null
[[nodiscard]] portus::Json find_seed(db::Database& db, double id);
//新しい順に 100 件。status が無ければ全部
[[nodiscard]] portus::Json list_seeds(db::Database& db, const std::optional<std::string>& status);

void dismiss_seed(db::Database& db, double id);
//article_id の記事になった
void finish_seed(db::Database& db, double id, const portus::Json& article_id);

}
