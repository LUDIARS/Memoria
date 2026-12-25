// Domain: books
#pragma once
//題名から書誌を探す (server/books/lookup.ts)。1 つの相手が断っても失敗にせず、次の相手へ聞く
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "books/candidate.hpp"
#include "books/book_settings.hpp"
#include "books/sources/access.hpp"
#include "chains/work.hpp"
#include "llm/runner.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::books {

struct LookupDeps {
	Access access;
	llm::Runner& llm;

	//打ち切る印だけを替えたもの
	[[nodiscard]] LookupDeps until(runtime::StopFlag stop) const { return { { access.env, std::move(stop), access.log }, llm }; }
};

struct Lookup {
	std::vector<Candidate> candidates;
	std::optional<std::string> warning;		//応えなかった相手があれば、画面に出す文
};

//step の下に search (google・ndl・guess) と covers の単位を足し、Google Books → 国会図書館 → LLM の順に、見つかるまで聞く。author は空でもよい。
//covers は、候補が無くても終わらせる
[[nodiscard]] Lookup look_up(const LookupDeps& deps, const Config& config, const std::string& title, const std::string& author, chains::Step& step);
//look_up の足す単位を、先に見せておく。後ろに続く単位は "covers" を待つ
void plan_lookup(chains::Step& step);

//題名が同じか、副題だけが付いた本。無ければ nullopt (部分一致だけの別の本で埋めないため)
[[nodiscard]] std::optional<Candidate> best_match(const std::vector<Candidate>& candidates, const std::string& title);

}
