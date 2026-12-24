// Domain: discord-integration
#pragma once
//スラッシュコマンドとボタンの働き (server/discord/slash-commands.ts・book-commands.ts と、message-router.ts のボタン)
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "discord/answer.hpp"
#include "discord/own_api.hpp"
#include "discord/posts.hpp"
#include "discord/recommendations.hpp"

namespace memoria::server::discord {

struct WrittenBook {
	std::string title;
	std::string author;					//空でもよい
	std::optional<double> rating;
	std::optional<std::string> memo;
};
struct AddedBook {
	double id = 0;
	std::string message;
	bool needs_rating = false;
};
//本棚の働き。どれも返す文を作る。外の相手や LLM を待つものがある
struct BookActions {
	std::function<AddedBook(const WrittenBook&)> add;
	std::function<std::optional<std::string>(double id, int rating)> rate;		//無い本なら nullopt
	std::function<std::string(const std::string& words)> shelf;
	std::function<std::string()> check_releases;
	std::function<std::string()> refresh_suggestions;
	std::function<std::string()> suggestions;
};

struct InteractionDeps {
	Desk desk;
	const OwnApi& api;
	//画面の順のタスク。Actio の返事を待つ
	std::function<std::vector<portus::Json>(double limit)> list_tasks;
	RecommendationMaker recommendations;
	BookActions books;
};

//INTERACTION_CREATE。知らないコマンドとボタンには何もしない
void handle_interaction(const InteractionDeps& deps, const Interaction& interaction);

}
