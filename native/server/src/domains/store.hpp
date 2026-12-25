// Domain: browsing-history
#pragma once
//domain_catalog の表 (ドメインの辞書)
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::domains {

//1 行。無ければ null
[[nodiscard]] portus::Json find(db::Database& db, std::string_view domain);
//今日・7 日・全部の訪問の数を付けた一覧。多く訪れた順
[[nodiscard]] portus::Json list_with_visits(db::Database& db, const std::optional<std::string>& search);
//閲覧の記録にある URL を、重なりなしで
[[nodiscard]] std::vector<std::string> list_visited_urls(db::Database& db);

//行が無ければ、分類待ちの行を作る。作ったら真
bool insert_pending(db::Database& db, std::string_view domain);
//分類待ちのまま残っているもの。新しい順に limit 件まで
[[nodiscard]] std::vector<std::string> list_pending(db::Database& db, int limit);

//nullopt の項目は、いまの値を残す (error だけは消す)
struct Patch {
	std::optional<std::string> title;
	std::optional<std::string> site_name;
	std::optional<std::string> description;
	std::optional<std::string> can_do;
	std::optional<std::string> kind;
	std::optional<std::string> status;
	std::optional<std::string> error;
};
//利用者が手で直した行の site_name・description・can_do・kind は変えない
void update(db::Database& db, std::string_view domain, const Patch& patch);
//分類待ちのままなら、取り消したことを残す。前の分類がある行は変えない
void cancel_pending(db::Database& db, std::string_view domain);
//利用者の手直し。来た項目だけを書き、以後は分類で上書きされないようにする
void update_by_user(db::Database& db, std::string_view domain, const portus::Json& changes);
void remove(db::Database& db, std::string_view domain);

}
