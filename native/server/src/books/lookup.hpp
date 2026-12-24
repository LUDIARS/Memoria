// Domain: books
#pragma once
//題名から書誌を探す (server/books/lookup.ts)。1 つの相手が断っても失敗にせず、次の相手へ聞く
#include <optional>
#include <string>
#include <vector>

#include "books/candidate.hpp"
#include "books/book_settings.hpp"
#include "books/sources/access.hpp"
#include "llm/runner.hpp"

namespace memoria::server::books {

struct LookupDeps {
	const Access& access;
	llm::Runner& llm;
};

struct Lookup {
	std::vector<Candidate> candidates;
	std::optional<std::string> warning;		//応えなかった相手があれば、画面に出す文
};

//Google Books → 国会図書館 → LLM の順に、見つかるまで聞く。author は空でもよい
[[nodiscard]] Lookup look_up(const LookupDeps& deps, const Config& config, const std::string& title, const std::string& author);

//題名が同じか、副題だけが付いた本。無ければ nullopt (部分一致だけの別の本で埋めないため)
[[nodiscard]] std::optional<Candidate> best_match(const std::vector<Candidate>& candidates, const std::string& title);

}
