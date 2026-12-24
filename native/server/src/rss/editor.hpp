// Domain: feed-ingestion
#pragma once
//LLM に頼んで、記事を採点・要約し、1 日のまとめを作る (server/rss の score.ts・summarize.ts・digest.ts)。どれも返事が来るまで戻らない
#include <chrono>
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "llm/runner.hpp"

namespace memoria::server::rss {

//ページの HTML を取る。HTML でなければ失敗にする
using PageFetcher = std::function<std::string(const std::string& url, std::chrono::milliseconds timeout)>;

struct EditorDeps {
	db::SharedDatabase& database;
	llm::Runner& llm;
	PageFetcher fetch_page;
	runtime::StopFlag stop;
	portus::Logger log;
};

class Editor {
public:
	explicit Editor(EditorDeps deps) : deps_(std::move(deps)) {}

	//興味テーマに照らした点を付ける。テーマが無いか、点が得られなければ nullopt (どちらも行に残る)
	std::optional<double> score(double article_id) const;
	//得られなければ nullopt
	std::optional<std::string> summarize(double article_id) const;
	//ここ 36 時間の記事から今日のまとめを作り、その行を返す。記事か返事が無ければ null。LLM の失敗は例外のまま
	[[nodiscard]] portus::Json make_digest() const;

private:
	[[nodiscard]] std::string page_of(const std::string& url) const;

	const EditorDeps deps_;
};

//いちばん新しいまとめ。無ければ null
[[nodiscard]] portus::Json latest_digest(db::Database& db);

}
