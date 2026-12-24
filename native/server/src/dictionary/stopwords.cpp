// Domain: memo-and-diary
#include "dictionary/stopwords.hpp"

#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "js/lower_case.hpp"

namespace memoria::server::dictionary {

portus::Json list_stopwords(db::Database& db) {
	return db::select_all(db, "SELECT word, lower, created_at FROM user_stopwords ORDER BY created_at DESC");
}

void add_stopword(db::Database& db, const std::string& word) {
	db::execute(db, "INSERT OR IGNORE INTO user_stopwords (word, lower) VALUES (?, ?)", { word, js::to_lower_case(word) });
}

bool remove_stopword(db::Database& db, const std::string& word) {
	return db::execute(db, "DELETE FROM user_stopwords WHERE lower = ?", { js::to_lower_case(portus::ecma_trim(word)) }).changes > 0;
}

}
