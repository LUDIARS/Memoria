// Domain: books
#pragma once
//読んだ本の傾向から薦める本を、LLM に聞く文と、その返事 (server/books/suggest-prompt.ts)
#include <string>
#include <vector>

#include "books/shelf.hpp"

namespace memoria::server::books {

[[nodiscard]] std::string suggest_prompt(const std::vector<Book>& favorites, const std::vector<Book>& read, int count);

struct Proposal {
	std::string title;
	std::string author;		//書かれていなければ空
	std::string reason;
};
[[nodiscard]] std::vector<Proposal> read_proposals(const std::string& reply);

}
