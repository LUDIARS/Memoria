// Domain: books
#pragma once
//Discord から本棚を使うときの働きと、返す文 (server/discord/actions/book.ts・notify/books.ts)
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "books/jobs.hpp"

namespace memoria::server::books {

struct Favorite {
	std::string title;
	std::string author;				//空でもよい
	std::optional<double> rating;
	std::optional<std::string> memo;
};

struct AddedFavorite {
	double id = 0;
	std::string message;
	bool needs_rating = false;		//評価を書かなかった
};

//良かった本を 1 冊足す。題名だけでも、書誌を探して補う。見つからなくても足す
[[nodiscard]] AddedFavorite add_favorite(Jobs& jobs, const Favorite& written, std::int64_t now_ms);
//評価を付けて、その結果の文を返す。無い本なら nullopt
[[nodiscard]] std::optional<std::string> rate(db::SharedDatabase& database, double id, int rating, std::int64_t now_ms);
//words が空なら、評価の高い本
[[nodiscard]] std::string shelf_text(db::SharedDatabase& database, const std::string& words);
[[nodiscard]] std::string check_releases_text(Jobs& jobs);
[[nodiscard]] std::string refresh_suggestions_text(Jobs& jobs);
[[nodiscard]] std::string suggestions_text(db::SharedDatabase& database);

//まだ知らせていない新刊と、年に 1 度の取り込みの催促を announce へ渡す。届いたもの (true) だけを、知らせたことにする
void announce_news(db::SharedDatabase& database, const std::function<bool(const std::string&)>& announce, std::int64_t now_ms);

}
