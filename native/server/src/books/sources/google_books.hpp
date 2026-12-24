// Domain: books
#pragma once
//Google Books (鍵は要らない)。洋書に強く、平均の評価が取れる
#include <optional>
#include <string>
#include <vector>

#include "books/candidate.hpp"
#include "books/sources/access.hpp"

namespace memoria::server::books {

struct GoogleQuery {
	std::string author;			//空の項目は使わない
	std::string title;
	std::string words;
	int limit = 20;
	bool newest_first = false;	//発売日の新しい順。ふだんは関わりの深い順
};

[[nodiscard]] std::vector<Candidate> search_google_books(const Access& access, const GoogleQuery& query);

}
