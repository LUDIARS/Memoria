// Domain: furusato-gifts
#pragma once
//「おすすめ」を書かせる依頼文
#include <string>

#include <portus/json.hpp>

namespace memoria::server::furusato {

struct SuggestionMaterial {
	double year = 0;
	double limit_yen = 0;
	double donated_yen = 0;
	portus::Json gifts;				//その年の返礼品
	portus::Json bookmarks;			//見ている途中の品
};

[[nodiscard]] std::string suggestion_prompt(const SuggestionMaterial& material);

}
