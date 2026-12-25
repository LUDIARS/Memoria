// Domain: discord-integration
#pragma once
//おすすめを作って見せる (server/discord/actions/recommend.ts・recommend-scheduler.ts)
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "chains/ledger.hpp"
#include "discord/posts.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::discord {

struct RecommendationMaker {
	std::function<std::optional<std::string>()> why_unavailable;
	//作り直して、おすすめの配列を返す。数分かかる。失敗は std::exception、stop での打ち切りは runtime::Stopped。stop が空なら、本体が終わるまで待つ
	std::function<portus::Json(const runtime::StopFlag& stop)> make;
	std::function<void()> cancel;		//待つのをやめた回を取り消す
};

//頼まれたときの返事: 題名を 5 つまで
[[nodiscard]] std::string recommendations_text(const RecommendationMaker& maker);

struct PostedRecommendations {
	bool is_ok = false;
	std::size_t count = 0;		//投稿できた数
};
//#recommend へ、1 つずつ別のメッセージで投稿する (リアクションと URL の写しのため)
PostedRecommendations post_recommendations(const Desk& desk, const RecommendationMaker& maker, chains::Ledger& ledger);
//上の中身。recommend と posts の単位を足して進める。{ items, posted }。作れないか、1 つも投稿できなければ例外
[[nodiscard]] portus::Json recommend_and_post(const Desk& desk, const RecommendationMaker& maker, chains::Step& step);

//同時に進める数を数える組。画面からのおすすめ作りも、チェーンにするときは同じ組にする
inline constexpr const char* kRecommendationLane = "recommendation";
inline constexpr const char* kPostTarget = "discord";

}
