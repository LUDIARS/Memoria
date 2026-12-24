// Domain: books
#pragma once
//楽天ブックスの検索 (アプリの ID が要る)。売れ筋の順が取れる
#include <string>
#include <vector>

#include "books/candidate.hpp"
#include "books/sources/access.hpp"

namespace memoria::server::books {

struct RakutenQuery {
	enum class Order { best_selling, newest };

	std::string application_id;
	std::string author;			//空の項目は使わない
	std::string title;
	std::string keyword;
	Order order = Order::best_selling;
	int limit = 10;
};

//best_selling のときだけ、順位 (sales_rank) が付く
[[nodiscard]] std::vector<Candidate> search_rakuten(const Access& access, const RakutenQuery& query);

}
