// Domain: feed-ingestion
#pragma once
//dig_sessions の表。1 回の調べものが 1 行で、結果は 3 段階 (検索結果・下見・本調査) で別々の列に入る
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "dig/prompt.hpp"

namespace memoria::server::dig {

//コードのレビューの、どのファイルから始めたか
struct ReviewOrigin {
	std::string repo;
	std::string date;
	std::string file;
};

std::int64_t insert(db::Database& db, const std::string& query, const std::optional<std::string>& theme, const std::optional<ReviewOrigin>& origin);

//1 回分。表の全部の列と、読んだ JSON の result・preview・raw_results。無ければ null
[[nodiscard]] portus::Json find(db::Database& db, double id);
//新しい順に 30 件
[[nodiscard]] portus::Json list(db::Database& db, const std::optional<std::string>& theme);
[[nodiscard]] portus::Json list_themes(db::Database& db);
[[nodiscard]] portus::Json list_for_review(db::Database& db, const ReviewOrigin& origin);
//同じテーマで済んだ、新しい 8 回分のまとめ
[[nodiscard]] ThemeContext theme_context(db::Database& db, const std::string& theme);

//行がもう消されていれば、何もしない
void save_search(db::Database& db, double id, const portus::Json& results);
void save_preview(db::Database& db, double id, const portus::Json& preview);
void save_research(db::Database& db, double id, const portus::Json& result);
void fail(db::Database& db, double id, std::string_view error);

//前に終わったときに途中だったものを、失敗にする。検索の相手などを残していないので、積み直せない。直した数を返す
std::size_t fail_interrupted(db::Database& db);

//消したら真
bool remove(db::Database& db, double id);

}
