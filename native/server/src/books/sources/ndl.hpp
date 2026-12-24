// Domain: books
#pragma once
//国立国会図書館サーチ (鍵は要らない)。和書の新刊がいちばん揃うので、新刊を探すときの主な相手にする
#include <string>
#include <vector>

#include "books/candidate.hpp"
#include "books/sources/access.hpp"

namespace memoria::server::books {

struct NdlQuery {
	std::string creator;		//空の項目は使わない
	std::string title;
	std::string from;			//"2026-01-02"。この日からあとに出たもの
	int limit = 30;
};

[[nodiscard]] std::vector<Candidate> search_ndl(const Access& access, const NdlQuery& query);

//届いた XML (RSS の形) の中の本
[[nodiscard]] std::vector<Candidate> read_ndl_answer(std::string_view xml);

}
