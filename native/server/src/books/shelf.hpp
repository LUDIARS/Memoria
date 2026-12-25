// Domain: books
#pragma once
//持っている本 (books 表)
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::books {

struct Book {
	double id = 0;
	std::optional<std::string> isbn13;
	std::optional<std::string> asin;
	std::string title;
	std::vector<std::string> authors;
	std::optional<std::string> publisher;
	std::optional<std::string> series;
	std::optional<std::string> published_on;
	std::optional<double> rating;				//1〜5
	std::optional<std::string> review;
	std::vector<std::string> tags;
	std::optional<std::string> read_on;
	std::optional<std::string> cover_url;
	std::string source;
	std::string created_at;
	std::string updated_at;
};

[[nodiscard]] portus::Json to_json(const Book& book);

struct Filter {
	std::optional<double> min_rating;
	std::string words;			//題名・著者・感想・札の部分一致。空なら絞らない
	std::string tag;
	double limit = 200;
	double offset = 0;
};

//評価の高い順、読んだ日の新しい順
[[nodiscard]] std::vector<Book> list(db::Database& db, const Filter& filter);
[[nodiscard]] portus::Json counts(db::Database& db);		//{ total, favorites, rated }
[[nodiscard]] std::optional<Book> find(db::Database& db, double id);
//ISBN が同じ本。無ければ、題名が同じ本
[[nodiscard]] std::optional<Book> find_same(db::Database& db, const std::optional<std::string>& isbn13, const std::string& title);
[[nodiscard]] std::set<std::string> owned_title_keys(db::Database& db);

//written は画面と同じ名前の項目 (title のほかは省ける)
Book insert(db::Database& db, const portus::Json& written, std::int64_t now_ms);
//patch にある項目だけを書く。無い本なら nullopt
std::optional<Book> update(db::Database& db, double id, const portus::Json& patch, std::int64_t now_ms);
//written (本の isbn13 の値) と同じ ISBN の、own_id でない本がもうあるか
[[nodiscard]] bool is_isbn_taken(db::Database& db, const portus::Json& written, std::optional<double> own_id);
//更新の時刻だけを進める。補えなかった本を、次に選ぶときの後ろへ回すため
void touch(db::Database& db, double id, std::int64_t now_ms);
bool remove(db::Database& db, double id);

//["a","b"] の形の列。壊れていれば空
[[nodiscard]] std::vector<std::string> read_list(const std::string& json);

}
