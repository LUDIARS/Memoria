// Domain: books
#pragma once
//新刊を追いかける相手 (server/books/watch.ts)。手では決めず、良かった本の著者とシリーズから毎回組み立てる
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "books/book_settings.hpp"
#include "db/schema/schema.hpp"

namespace memoria::server::books {

enum class WatchKind { author, series };
[[nodiscard]] const char* name_of(WatchKind kind);

struct WatchTarget {
	WatchKind kind = WatchKind::author;
	std::string value;
	int book_count = 0;			//持っている冊数
	double top_rating = 0;		//その中でいちばん高い評価
};

[[nodiscard]] portus::Json to_json(const WatchTarget& target);

//冊数の多い順、評価の高い順。設定した数まで
[[nodiscard]] std::vector<WatchTarget> watch_targets(db::Database& db, const Config& config);

}
