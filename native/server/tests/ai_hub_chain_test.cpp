// Domain: ai-hub
//AI の記事と助言を、チェーンで始めたときの単位と、行に残るもの
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "ai_hub/routes.hpp"
#include "chain_bench.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kArticle = "# 題名\n\n本文";
constexpr const char* kTags = R"([{"category":"言語","value":"C++"}])";

struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies) : ChainBench(std::move(replies), { "article_topics", "article_write", "article_tags", "ai_advice" }) {
		const auto nothing = [](db::Database&) { return Json(); };
		const ai_hub::RouteDeps deps{
			.digest = { database, llm, writer, chains, [](const char*) { return std::optional<std::string>("/nowhere"); }, {} },
			.advice = {
				.database = database, .llm = llm,
				.sources = {
					.diaries = [](db::Database&, const std::string&, const std::string&) { return Json::array(); }, .commits = [](db::Database&) { return Json::array(); },
					.latest_recommendation = nothing, .latest_news_digest = nothing,
					.unfinished_tasks = [](int) -> std::vector<Json> { throw std::runtime_error("Actio に届かない"); },
				},
				.chains = chains, .log = {},
			},
			.send_to_tabula = [this](const Json&) { return send(); },
			.guard_tabula = [](http::Routes routes) { return routes; },
		};
		http::Routes routes = ai_hub::article_routes(deps);
		http::append(routes, ai_hub::making_routes(deps));
		serve(std::move(routes));
	}
	void add_articles(int count) {
		for (int i = 0; i < count; ++i) run(R"(INSERT INTO ai_articles (title, body_md, tags) VALUES ('題', '本文', '[{"category":"プロジェクト","value":"M"}]'))");
	}

	ai_hub::Writer writer{ llm, portus::Logger{} };
	std::function<Json()> send = [] { return Json::object({ { "note", Json::object({ { "id", "n-1" } }) }, { "url", "http://127.0.0.1:1/x" }, { "size", 0.5 } }); };
};

std::string refusal(const portus::Reply& reply) {
	return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
}

}

TEST(ai_seed_chain, "AI 記事のチェーン: ネタが記事になり、タグだけの失敗では止まらない") {
	Desk desk({ chat_reply(kArticle), canned_json(Json::object({}), 500) });
	desk.run("INSERT INTO ai_article_seeds (title, status) VALUES ('ネタ', 'pending')");
	CHECK_STR(refusal(desk.begin("/api/ai/seeds/9/request")), "404 MEMORIA_NOT_FOUND");
	(void)desk.begin("/api/ai/seeds/1/request");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "tags"), "failed: llm-failed");
	CHECK_STR(unit_named(envelope, "write").at("result").dump(), R"({"title":"題名","chars":2})");
	CHECK_STR(envelope.at("data").at("article").at("body_md").as_string(), "本文");
	CHECK_STR(desk.text("SELECT status || article_id FROM ai_article_seeds"), "done1");
}

TEST(ai_seed_chain_fails, "AI 記事のチェーン: 書けなければ、続きは飛ばし、ネタは残る") {
	Desk desk({ canned_json(Json::object({}), 500) });
	desk.run("INSERT INTO ai_article_seeds (title, status) VALUES ('ネタ', 'pending')");
	(void)desk.begin("/api/ai/seeds/1/request");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "failed");
	CHECK_STR(status_of(envelope, "write"), "failed: llm-failed");
	CHECK_STR(status_of(envelope, "save"), "skipped");
	CHECK_STR(desk.text("SELECT status FROM ai_article_seeds"), "pending");
}

TEST(ai_digest_chain, "1 日のまとめのチェーン: 書けた記事には本文を付けずに返し、残りはネタになる") {
	Desk desk({ chat_reply(R"([{"title":"一"},{"title":"二"}])"), chat_reply(kArticle), chat_reply(kTags) });
	desk.run("INSERT INTO app_settings (key, value) VALUES ('ai_digest.max_articles', '1')");
	CHECK_STR(refusal(desk.begin("/api/ai/digest/run-now", R"(,"date":"きのう")")), "400 MEMORIA_INVALID_ARGUMENT");
	(void)desk.begin("/api/ai/digest/run-now", R"(,"date":"2026-01-02")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_EQ(unit_named(envelope, "topics").at("result").at("count").as_number(), 2.0);
	CHECK_EQ(unit_named(envelope, "article").at("result").at("articleId").as_number(), 1.0);
	const Json& article = envelope.at("data").at("articles").items().front();
	CHECK_STR(article.at("title").as_string(), "題名");
	CHECK(article.find("body_md") == nullptr);
	CHECK_STR(desk.text("SELECT title || for_date FROM ai_article_seeds"), "二2026-01-02");
}

TEST(ai_digest_chain_article_fails, "1 日のまとめのチェーン: 記事を書けなくても、題材をネタにして終わる") {
	Desk desk({ chat_reply(R"([{"title":"一"}])"), canned_json(Json::object({}), 500) });
	(void)desk.begin("/api/ai/digest/run-now", R"(,"date":"2026-01-02")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "article"), "failed: child-failed");
	CHECK_EQ(unit_named(envelope, "articles").at("result").at("written").as_number(), 0.0);
	CHECK_STR(desk.text("SELECT title FROM ai_article_seeds"), "一");
}

TEST(ai_advice_chain, "助言のチェーン: タスクの置き場に届かなくても、読めなかったと断って書く") {
	Desk desk({ chat_reply("助言の本文") });
	(void)desk.begin("/api/ai/advice/run-now", R"(,"date":"2026-01-02")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "tasks"), "failed: actio-unavailable");
	CHECK_STR(envelope.at("data").at("advice").at("body_md").as_string(), "助言の本文");
	CHECK(desk.api.requests().front().find("(タスクは読めなかった)") != std::string::npos);
}

TEST(ai_advice_chain_cancel, "助言のチェーン: 取り消すと、助言は増えない") {
	Desk desk({ "" });
	(void)desk.begin("/api/ai/advice/run-now");
	CHECK(desk.asked(1));
	desk.cancel();
	CHECK_STR(state_of(desk.finish()), "cancelled");
	CHECK_STR(desk.text("SELECT COUNT(*) FROM ai_advice"), "0");
}

TEST(ai_retag_chain, "タグの付け直しのチェーン: 1 度に 100 件までを 10 件ずつの束で直し、残りの数を返す") {
	Desk desk(std::vector<std::string>(100, chat_reply(kTags)));
	desk.add_articles(103);
	(void)desk.begin("/api/ai/articles/retag");
	const Json envelope = desk.finish();
	CHECK_STR(envelope.at("data").dump(), R"({"updated":100,"considered":100,"remaining":3})");
	CHECK_EQ(unit_named(envelope, "batch").at("result").at("updated").as_number(), 10.0);
	CHECK_STR(desk.text(R"(SELECT COUNT(*) FROM ai_articles WHERE tags = '[{"category":"プロジェクト","value":"M"},{"category":"言語","value":"C++"}]')"), "100");
}

TEST(ai_retag_chain_fails, "タグの付け直しのチェーン: 束の全部が駄目なら、その束は失敗で、根は終わる") {
	Desk desk({ canned_json(Json::object({}), 500) });
	desk.add_articles(1);
	(void)desk.begin("/api/ai/articles/retag", R"(,"id":1)");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "batch"), "failed: llm-failed");
	CHECK_EQ(envelope.at("data").at("updated").as_number(), 0.0);
}

TEST(ai_transcribe_chain, "Tabula へ写すチェーン: 番号と開く番地だけを返し、届かなければ記事は変わらない") {
	Desk desk({});
	desk.add_articles(1);
	(void)desk.begin("/api/ai/articles/1/transcribe");
	CHECK_STR(desk.finish().at("data").dump(), R"({"note":{"id":"n-1"},"url":"http://127.0.0.1:1/x"})");
	CHECK_STR(desk.text("SELECT note_id FROM ai_articles"), "n-1");

	Desk broken({});
	broken.add_articles(1);
	broken.send = []() -> Json { throw std::runtime_error("届かない"); };
	(void)broken.begin("/api/ai/articles/1/transcribe");
	const Json envelope = broken.finish();
	CHECK_STR(status_of(envelope, "import"), "failed: tabula-unavailable");
	CHECK_STR(unit_named(envelope, "import").at("effect").as_string(), "unknown");
	CHECK_STR(broken.text("SELECT COUNT(*) FROM ai_articles WHERE note_id IS NULL"), "1");
}
