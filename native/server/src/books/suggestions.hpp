// Domain: books
#pragma once
//薦める本の一覧と、もう薦めない本 (book_suggestions・book_suggestion_blocks 表)
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "books/candidate.hpp"
#include "db/schema/schema.hpp"

namespace memoria::server::books {

//薦める根拠
enum class Origin { llm, rakuten_ranking, google_rating };
[[nodiscard]] const char* name_of(Origin origin);

struct Draft {
	Candidate candidate;
	Origin origin = Origin::llm;
	std::string reason;
	double score = 0;		//大きいほど上に出す
};

[[nodiscard]] portus::Json list_suggestions(db::Database& db);
//消していない一覧を、まるごと入れ替える
void replace_suggestions(db::Database& db, const std::vector<Draft>& drafts, std::int64_t now_ms);
//一覧から消し、同じ題名を二度と薦めない。無ければ false
bool dismiss_suggestion(db::Database& db, double id, std::int64_t now_ms);
[[nodiscard]] std::set<std::string> blocked_title_keys(db::Database& db);

}
