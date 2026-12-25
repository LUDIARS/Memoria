// Domain: discord-integration
#pragma once
//決まった時刻の投稿: 今日のニュースのまとめ (news.ts)・昨日の日記の要約 (diary-summary.ts)・おすすめ (recommend-scheduler.ts)
#include <cstdint>
#include <functional>
#include <string>

#include <portus/json.hpp>

#include "discord/posts.hpp"
#include "discord/recommendations.hpp"

namespace memoria::server::discord {

//今日のまとめの行。無ければ作る (LLM を待つ)。作れなければ null か std::exception
using FindDigest = std::function<portus::Json()>;
//その日の日記の行。無ければ null
using FindDiary = std::function<portus::Json(const std::string& date)>;

struct PostedNews {
	bool is_ok = false;
	std::string reason;		//設定で切ってあるときだけ
};
//今日のまとめを #news へ
PostedNews post_news(const Desk& desk, const FindDigest& find_digest);

//時刻が来ていて、今日の分がまだなら送る。どれも 1 分ごとに呼ぶ
void post_news_at(const Desk& desk, const FindDigest& find_digest, std::int64_t now_ms);
void post_recommendations_at(const Desk& desk, const RecommendationMaker& maker, chains::Ledger& ledger, std::int64_t now_ms);
//既定は 7:30。日記がまだできていなければ、昼まで待つ
void post_diary_at(const Desk& desk, const FindDiary& find_diary, std::int64_t now_ms);

}
