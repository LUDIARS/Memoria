// Domain: feed-ingestion
#pragma once
//LLM に頼んで、記事を採点・要約し、1 日のまとめを作る (server/rss の score.ts・summarize.ts・digest.ts)
#include <chrono>
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "llm/runner.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::rss {

//ページの HTML を取る。HTML でなければ失敗にする
using PageFetcher = std::function<std::string(const std::string& url, std::chrono::milliseconds timeout, const runtime::StopFlag& stop)>;

struct EditorDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	chains::Ledger& chains;
	PageFetcher fetch_page;
	portus::Logger log;
};

//同時に進める数を数える組。対象は記事の番号 (まとめは kDigestTarget)
inline constexpr const char* kScoreLane = "rss-score";
inline constexpr const char* kSummaryLane = "rss-summary";
inline constexpr const char* kDigestLane = "rss-digest";
inline constexpr const char* kDigestTarget = "latest";

//記事 1 つを採点する単位
[[nodiscard]] chains::Part score_part(double article_id);

class Editor {
public:
	explicit Editor(EditorDeps deps) : deps_(std::move(deps)) {}

	//今の口。どれも返事が来るまで戻らない。
	//興味テーマに照らした点を付ける。テーマが無いか、点が得られなければ nullopt (どちらも行に残る)
	std::optional<double> score(double article_id) const;
	//得られなければ nullopt
	std::optional<std::string> summarize(double article_id) const;
	//ここ 36 時間の記事から今日のまとめを作り、その行を返す。記事か返事が無ければ null。LLM の失敗は例外のまま
	[[nodiscard]] portus::Json make_digest() const;
	//今日のまとめ。無ければ、上と同じに作る
	[[nodiscard]] portus::Json todays_digest() const;

	//チェーンで始める。裏で動かし、終われば data に今の口と同じもの (点は文字列) を入れる
	void start_score(double article_id, const chains::WorkPtr& work) const;
	void start_summary(double article_id, const chains::WorkPtr& work) const;
	void start_digest(const chains::WorkPtr& work) const;

	//単位の中身。失敗は例外 (点の付かなかった理由は行にも残る)。
	//unit がそのまま採点の単位になる。テーマが無ければ、LLM に聞かずに nullopt
	std::optional<double> score(double article_id, chains::Step& unit) const;
	//step の下に page と summarize を足す
	std::string summarize(double article_id, chains::Step& step) const;
	//step の下に select と compose を足す
	[[nodiscard]] portus::Json make_digest(chains::Step& step) const;
	//今日のまとめ。無ければ step の下で作る
	[[nodiscard]] portus::Json todays_digest(chains::Step& step) const;

private:
	[[nodiscard]] portus::Json score_one(double article_id, chains::Step& step, std::optional<double>& value) const;
	[[nodiscard]] portus::Json summarize_one(double article_id, chains::Step& step) const;
	[[nodiscard]] portus::Json digest_once(chains::Step& step) const;
	[[nodiscard]] portus::Json shown_article(double article_id) const;

	const EditorDeps deps_;
};

//いちばん新しいまとめ。無ければ null
[[nodiscard]] portus::Json latest_digest(db::Database& db);

}
