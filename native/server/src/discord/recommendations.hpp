// Domain: discord-integration
#pragma once
//おすすめを作って見せる (server/discord/actions/recommend.ts・recommend-scheduler.ts)
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "discord/posts.hpp"

namespace memoria::server::discord {

struct RecommendationMaker {
	std::function<std::optional<std::string>()> why_unavailable;
	//作り直して、おすすめの配列を返す。数分かかる。失敗は std::exception
	std::function<portus::Json()> make;
};

//頼まれたときの返事: 題名を 5 つまで
[[nodiscard]] std::string recommendations_text(const RecommendationMaker& maker);

struct PostedRecommendations {
	bool is_ok = false;
	std::size_t count = 0;		//作れた数。投稿するのは、そのうち 6 つまで
};
//#recommend へ、1 つずつ別のメッセージで投稿する (リアクションと URL の写しのため)
PostedRecommendations post_recommendations(const Desk& desk, const RecommendationMaker& maker);

}
