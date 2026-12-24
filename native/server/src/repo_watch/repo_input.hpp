// Domain: concordia-integration
#pragma once
//画面で入れたリポの書き方を揃える (server/lib/repo-watch.ts の parseRepoInput)
#include <optional>
#include <string>
#include <string_view>

namespace memoria::server::repo_watch {

struct Repo {
	std::string owner;
	std::string name;

	[[nodiscard]] std::string slug() const { return owner + "/" + name; }
	[[nodiscard]] std::string html_url() const { return "https://github.com/" + slug(); }
};

struct ParsedRepo {
	std::optional<Repo> repo;
	std::string error;			//repo が無いときに、画面に出す文
};
//https://github.com/o/n (続きのパスは捨てる)・github.com/o/n・git@github.com:o/n.git・o/n のどれか
[[nodiscard]] ParsedRepo parse_repo_input(std::string_view raw);

}
