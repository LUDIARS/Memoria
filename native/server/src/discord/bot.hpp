// Domain: discord-integration
#pragma once
//Discord の Bot。設定がそろっていれば起動してつなぎ、ほかの領域の知らせも投稿する (server/discord/index.ts・client.ts)
//  うまく動かなくても、本体のほかの働きは止めない
#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "config.hpp"
#include "db/shared_database.hpp"
#include "discord/activity_capture.hpp"
#include "discord/interactions.hpp"
#include "discord/monitor.hpp"
#include "discord/morning_posts.hpp"
#include "discord/recommendations.hpp"
#include "llm/runner.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::discord {

struct BotDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	chains::Ledger& chains;
	EnvLookup env;
	runtime::StopFlag stop;
	portus::Logger log;
	int own_port = 0;				//この本体の待ち受けの番号
	RecordActivity record;
	std::function<std::vector<portus::Json>(double limit)> list_tasks;
	CountDueTasks count_due_tasks;
	RecommendationMaker recommendations;
	BookActions books;
	//新刊と、年に 1 度の取り込みの催促を announce へ渡す。届いたら true
	std::function<void(const std::function<bool(const std::string&)>& announce)> announce_books;
	FindDigest find_digest;
	FindDiary find_diary;
};

//Thread-safety: start と stop は main のスレッドだけが呼ぶ。is_ready と投稿は、start の後ならどのスレッドから呼んでもよい
class Bot {
public:
	explicit Bot(BotDeps deps);
	~Bot();
	Bot(const Bot&) = delete;
	Bot& operator=(const Bot&) = delete;

	//設定が足りなければ、理由を記録して何もしない。つなぐのは裏で行う。設定を変えたら、本体を起こし直す
	void start();
	//本体の停止の印を立ててから呼ぶ。動いている仕事が終わるのを待つ
	void stop();

	//投稿できるか。下の投稿は、できなければ false を返す
	[[nodiscard]] bool is_ready() const { return is_ready_; }
	bool post(const std::string& kind, const std::string& text);
	bool announce(const std::string& text);
	bool post_briefing(const std::vector<std::string>& parts);
	[[nodiscard]] PostedNews post_news(const FindDigest& find_digest);
	[[nodiscard]] PostedRecommendations post_recommendations();

	//チェーンで頼まれた分を、裏で送る。結果は { messageId } と { items, posted }。
	//つないでいなければ、始めた後の単位が not-ready で失敗する
	void start_announcement(const std::string& text, const chains::WorkPtr& work);
	void start_recommendations(const chains::WorkPtr& work);
	//おすすめを作って投稿できない理由。できるなら nullopt
	[[nodiscard]] std::optional<std::string> why_no_recommendations() const;

private:
	class Live;		//つないでいる間だけ要るもの

	const BotDeps deps_;
	std::atomic<bool> is_ready_{ false };
	std::unique_ptr<Live> live_;
};

}
