// Domain: activity-tracking
#pragma once
//applications の表 (使ったアプリの辞書。鍵は実行ファイルの名前)
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::applications {

//行が無ければ、分類待ちの行を作る。作ったら真
bool insert_pending(db::Database& db, std::string_view process_name);
//分類待ちのまま残っているもの。新しい順に limit 件まで
[[nodiscard]] std::vector<std::string> list_pending(db::Database& db, int limit);

struct Classification {
	std::string name;
	std::string kind;		//game・work・browser・messaging・media・creative・other
	std::string description;
};
//利用者が手で直した行の値は変えない
void save(db::Database& db, std::string_view process_name, const Classification& found);
//分類待ちのままなら、取り消したことを残す
void cancel_pending(db::Database& db, std::string_view process_name);
void save_failure(db::Database& db, std::string_view process_name, std::string_view error);

//ストアなどで中身が分かったもの。行が無ければ作る。null の項目は前の値を残す
struct KnownApplication {
	std::string name;
	std::string kind;
	portus::Json description;
	portus::Json icon_url;
};
void save_known(db::Database& db, std::string_view process_name, const KnownApplication& found);

//無ければ null
[[nodiscard]] portus::Json find(db::Database& db, const std::string& process_name);
[[nodiscard]] portus::Json list(db::Database& db);
//画面で直した値 (文字列の name・kind・description だけ)。行が無ければ作る
void save_edit(db::Database& db, const std::string& process_name, const portus::Json& edit);

}
