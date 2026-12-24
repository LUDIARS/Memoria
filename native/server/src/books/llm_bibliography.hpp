// Domain: books
#pragma once
//書誌の相手から見つからなかった本を、LLM に聞く (server/books/llm-bib.ts)
#include <optional>
#include <string>

#include "books/candidate.hpp"
#include "books/lookup.hpp"

namespace memoria::server::books {

[[nodiscard]] std::string bibliography_prompt(const std::string& title, const std::string& author);

struct Guess {
	std::string title;
	std::vector<std::string> authors;
	std::optional<std::string> isbn13;		//確かめる前のもの
};
//返事から読む。著者も ISBN も無ければ nullopt
[[nodiscard]] std::optional<Guess> read_guess(const std::string& reply, const std::string& asked_title);

//ISBN は、openBD に本当にあるときだけ使い、その書誌を正とする。確かめられなければ、題名と著者だけを返す
[[nodiscard]] std::optional<Candidate> guess_bibliography(const LookupDeps& deps, const std::string& title, const std::string& author);

}
