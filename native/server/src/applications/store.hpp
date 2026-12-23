#pragma once
//applications の表 (使ったアプリの辞書。鍵は実行ファイルの名前)
#include <optional>
#include <string>
#include <string_view>

#include "db/schema/schema.hpp"

namespace memoria::server::applications {

//行が無ければ、分類待ちの行を作る。作ったら真
bool insert_pending(db::Database& db, std::string_view process_name);

struct Classification {
	std::string name;
	std::string kind;		//game・work・browser・messaging・media・creative・other
	std::string description;
};
//利用者が手で直した行の値は変えない
void save(db::Database& db, std::string_view process_name, const Classification& found);
void save_failure(db::Database& db, std::string_view process_name, std::string_view error);

}
