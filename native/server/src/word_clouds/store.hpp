// Domain: word-clouds
#pragma once
//word_clouds の表。ある語から次のクラウドを作ると、parent_cloud_id で木に繋がる
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::word_clouds {

struct NewCloud {
	std::string origin;		//"bookmarks"・"bookmark"・"dig"・"merged"
	std::string label;
	std::optional<double> dig_id = {};
	std::optional<double> bookmark_id = {};
	std::optional<double> parent_id = {};
	std::optional<std::string> parent_word = {};
};
std::int64_t insert(db::Database& db, const NewCloud& cloud);

void save_result(db::Database& db, double id, const portus::Json& result);
void fail(db::Database& db, double id, std::string_view error);
//前に終わったときに途中だったものを、失敗にする。元の文を残していないので、積み直せない。直した数を返す
std::size_t fail_interrupted(db::Database& db);

//1 件。表の全部の列と、読んだ JSON の result。無ければ null
[[nodiscard]] portus::Json find(db::Database& db, double id);
//新しい順に 30 件
[[nodiscard]] portus::Json list(db::Database& db);
//そのブックマークから作って済んだ、いちばん新しいもの。無ければ null
[[nodiscard]] portus::Json latest_of_bookmark(db::Database& db, double bookmark_id);
//同じ親から作って済んだ、ほかのもの
[[nodiscard]] portus::Json list_siblings(db::Database& db, double id, const portus::Json& parent_id);

[[nodiscard]] std::optional<double> parent_of(db::Database& db, double id);
//id から作って済んだもの
[[nodiscard]] std::vector<double> children_of(db::Database& db, double id);

}
