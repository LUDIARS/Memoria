// Domain: feed-ingestion
//RSS の仕事を、チェーンで始めたときの単位と、行に残るもの
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "chain_bench.hpp"
#include "net/fetch_error.hpp"
#include "rss/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kJudged = R"({"score":0.75,"matched":"","reason":"理由"})";

struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies) : ChainBench(std::move(replies), { "rss_score", "rss_summarize", "rss_digest" }) {
		run("INSERT INTO rss_interests (label, prompt) VALUES ('題', '説明')");
		http::Routes routes = rss::feed_routes(deps());
		http::append(routes, rss::article_routes(deps()));
		serve(std::move(routes));
	}
	~Desk() {
		*stop = true;
		chains.request_stop();
		background.stop();
		chains.join();		//仕事が下のものを使っている
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	rss::RouteDeps deps() {
		return { database, collector, editor, background, chains, stop, [this](const std::function<Json()>& find_digest) {
			posted = find_digest().at("content").as_string();
			return post;
		} };
	}
	//番号の付いたフィード。パスが /bad なら取れず、/html なら読めない
	void add_feed(const std::string& path) { run("INSERT INTO rss_feeds (url) VALUES ('http://a.test" + path + "')"); }
	void add_article(const std::string& more = "'2026-01-01T00:00:00Z'") {
		run("INSERT INTO rss_articles (feed_id, guid, url, title, published_at) SELECT 1, 'g' || COUNT(*), 'http://a.test/x', '記事', " + more + " FROM rss_articles");
	}
	static std::string fetch(const std::string& url) {
		if (url.ends_with("/bad")) throw net::FetchError("503");
		if (url.ends_with("/html")) return "<html></html>";
		return "<rss><channel><item><title>新しい記事</title><link>" + url + "</link></item></channel></rss>";
	}

	rss::DiscordPost post{ true, "" };
	std::string posted;
	std::function<std::string()> page = [] { return std::string("<p>本文</p>"); };
	rss::Editor editor{ { .database = database, .llm = llm, .chains = chains, .fetch_page = [this](const std::string&, std::chrono::milliseconds, const runtime::StopFlag&) { return page(); }, .log = {} } };
	rss::Collector collector{ { .database = database, .editor = editor, .chains = chains, .notify = [](const push::Notice&) {}, .fetch_feed = [](const std::string& url, const runtime::StopFlag&) { return fetch(url); }, .stop = stop, .log = {} } };
	rss::Background background{ { database, collector, stop, {} } };
};

std::string refusal(const portus::Reply& reply) {
	return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
}

}

TEST(rss_round_chain, "RSS のチェーン: 取れないフィードがあっても、ほかの記事を採点して終える") {
	Desk desk({ chat_reply(kJudged) });
	for (const char* path : { "/bad", "/html", "/ok" }) desk.add_feed(path);
	(void)desk.begin("/api/rss/refresh");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(envelope.at("data").dump(), R"({"feeds":3,"newArticles":1,"scored":1,"summarized":0,"notified":0})");
	std::map<std::string, std::string> visits;
	for (const Json& unit : envelope.at("trace").items()) {
		if (unit.at("name").as_string() == "visit") visits[unit.at("key").as_string()] = unit.at("error").at("kind").as_string();
	}
	CHECK(visits == (std::map<std::string, std::string>{ { "1", "feed-unreachable" }, { "2", "feed-unreadable" }, { "3", "" } }));
	CHECK_STR(unit_named(envelope, "score").at("result").dump(), R"({"score":"0.75","matched":null})");
	CHECK(unit_named(envelope, "notify").is_null());		//切ってある段は作らない
	CHECK_STR(desk.text("SELECT ai_status || ai_score FROM rss_articles"), "done0.75");
}

TEST(rss_feed_chain, "RSS のチェーン: 登録したフィードを取る。取れなくても、登録は残る") {
	Desk desk({ chat_reply(kJudged) });
	CHECK_STR(refusal(desk.begin("/api/rss/feeds", R"(,"url":"http://127.0.0.1/")")), "400 MEMORIA_INVALID_ARGUMENT");
	(void)desk.begin("/api/rss/feeds", R"(,"url":"http://8.8.8.8/bad","category":"技術")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "visit"), "failed: feed-unreachable");
	CHECK_STR(status_of(envelope, "scoring"), "succeeded");		//採点する記事が無い
	CHECK_STR(envelope.at("data").at("feed").at("category").as_string(), "技術");
	CHECK_STR(desk.text("SELECT last_error FROM rss_feeds"), "503");
}

TEST(rss_duplicate_feed_chain, "RSS のチェーン: 登録済みのフィードは save が失敗し、取りに行かない") {
	Desk desk({});
	desk.run("INSERT INTO rss_feeds (url) VALUES ('http://8.8.8.8/x')");
	(void)desk.begin("/api/rss/feeds", R"(,"url":"http://8.8.8.8/x")");
	const Json envelope = desk.finish();
	CHECK_STR(status_of(envelope, "save"), "failed: duplicate");
	CHECK_STR(status_of(envelope, "visit"), "skipped");
	CHECK_STR(state_of(envelope), "failed");
}

TEST(rss_refresh_chain, "RSS のチェーン: 1 つのフィードが読めなければ、根も失敗") {
	Desk desk({});
	desk.add_feed("/html");
	CHECK_STR(refusal(desk.begin("/api/rss/feeds/9/refresh")), "404 MEMORIA_NOT_FOUND");
	(void)desk.begin("/api/rss/feeds/1/refresh");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "failed");
	CHECK_STR(status_of(envelope, "visit"), "failed: feed-unreadable");
	const Json today = Json::parse(desk.call("POST", "/api/rss/feeds/1/refresh").body);
	CHECK(!today.at("ok").as_bool() && !today.at("error").as_string().empty());
}

TEST(rss_score_chain, "RSS のチェーン: 点は文字列で返り、読めない返事は失敗として行にも残る") {
	Desk desk({ chat_reply("点は 5 です"), chat_reply(kJudged) });
	desk.add_feed("/ok");
	desk.add_article();
	(void)desk.begin("/api/rss/articles/1/score");
	CHECK_STR(status_of(desk.finish(), "score"), "failed: unreadable-answer");
	CHECK_STR(desk.text("SELECT ai_status || ai_reason FROM rss_articles"), "errorAI 応答を解釈できませんでした");
	const Json today = Json::parse(desk.call("POST", "/api/rss/articles/1/score").body);
	CHECK_EQ(today.at("score").as_number(), 0.75);
	CHECK_EQ(today.at("article").at("ai_score").as_number(), 0.75);
}

TEST(rss_summary_chain, "RSS のチェーン: ページが読めなくても、フィードの概要だけで要約する") {
	Desk desk({ chat_reply("要約です") });
	desk.add_feed("/ok");
	desk.add_article();
	desk.run("UPDATE rss_articles SET ai_score = 0.5");
	desk.page = []() -> std::string { throw std::runtime_error("404"); };
	(void)desk.begin("/api/rss/articles/1/summarize");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "page"), "failed: page-unreachable");
	CHECK_STR(envelope.at("data").at("summary").as_string(), "要約です");
	CHECK_STR(envelope.at("data").at("article").at("ai_score").as_string(), "0.5");
}

TEST(rss_digest_chain, "RSS のチェーン: 素材が無ければ、まとめを書かせない") {
	Desk desk({});
	(void)desk.begin("/api/rss/digest");
	const Json envelope = desk.finish();
	CHECK_STR(status_of(envelope, "select"), "failed: no-material");
	CHECK_STR(status_of(envelope, "compose"), "skipped");
	CHECK_EQ(desk.call("POST", "/api/rss/digest").status, 400);
}

TEST(rss_discord_chain, "RSS のチェーン: まとめを作って投稿する。Bot がつながっていなければ、まとめだけが残る") {
	Desk desk({ chat_reply("# 今日") });
	desk.add_feed("/ok");
	desk.add_article("strftime('%Y-%m-%dT%H:%M:%SZ', 'now')");
	desk.post = { false, "not_ready" };
	(void)desk.begin("/api/rss/discord-post");
	const Json envelope = desk.finish();
	CHECK_STR(status_of(envelope, "digest"), "succeeded");
	CHECK_STR(status_of(envelope, "compose"), "succeeded");
	CHECK_STR(status_of(envelope, "post"), "failed: bot-not-ready");
	CHECK_STR(desk.text("SELECT content FROM rss_digests"), "# 今日");
	desk.post = { true, "" };
	CHECK_EQ(desk.call("POST", "/api/rss/discord-post").status, 200);		//もう作ってあるので、LLM には聞かない
	CHECK_STR(desk.posted, "# 今日");
}

TEST(rss_rescore_chain, "RSS のチェーン: 点を消して付け直し、付かなかった数も返す") {
	Desk desk({ chat_reply(kJudged), canned_json(Json::object({}), 500) });
	desk.add_feed("/ok");
	for (int i = 0; i < 2; ++i) desk.add_article();
	desk.run("UPDATE rss_articles SET ai_status = 'done'");
	(void)desk.begin("/api/rss/rescore");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(envelope.at("data").dump(), R"({"scored":1,"failed":1})");
	CHECK_EQ(unit_named(envelope, "reset").at("result").at("articles").as_number(), 2.0);
}

TEST(rss_cancel_chain, "RSS のチェーン: 取り消すと採点を打ち切り、記事は採点待ちのまま残る") {
	Desk desk({ "" });
	desk.add_feed("/ok");
	desk.add_article();
	(void)desk.begin("/api/rss/articles/1/score");
	CHECK(desk.asked(1));
	desk.cancel();
	CHECK_STR(state_of(desk.finish()), "cancelled");
	CHECK_STR(desk.text("SELECT ai_status FROM rss_articles"), "pending");
}
