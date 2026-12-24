// Domain: memo-and-diary
#pragma once
//図とワードクラウドに出さない語 (user_stopwords)
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::dictionary {

//新しい順
[[nodiscard]] portus::Json list_stopwords(db::Database& db);
//もうあれば何もしない
void add_stopword(db::Database& db, const std::string& word);
//大文字と小文字を区別せずに消す。消したら真
bool remove_stopword(db::Database& db, const std::string& word);

}
