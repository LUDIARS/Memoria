// Domain: browsing-history
//ドメインとアプリの分類を、チェーンで始めたときの単位と、行に残るもの
#include <functional>
#include <string>
#include <vector>

#include "applications/routes.hpp"
#include "chain_bench.hpp"
#include "domains/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kSite = R"({"site_name":"名前","description":"概要","can_do":"- 読む","kind":"ブログ"})";
constexpr const char* kApplication = R"({"name":"エディタ","kind":"work","description":"書く"})";

struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies) : ChainBench(std::move(replies), { "domain_classify", "app_classify" }) {
		http::Routes routes = domains::routes({ database, llm, queue, chains, [](const std::string& domain, const runtime::StopFlag&) -> domains::HomePage {
			if (domain == "gone.test") throw chains::Failure("page-unavailable", true, "HTTP 404");
			return { .status = 200, .title = domain + " の題", .description = "", .body_sample = "" };
		} });
		http::append(routes, applications::routes({ database, llm, queue, chains }));
		serve(std::move(routes));
	}
};

std::string refusal(const portus::Reply& reply) {
	return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
}

}

TEST(domain_chain, "ドメインのチェーン: 足したドメインの分類が届く。この端末の名前は断る") {
	Desk desk({ chat_reply(kSite) });
	CHECK_STR(refusal(desk.begin("/api/domains/from-url", R"(,"url":"http://localhost/")")), "400 MEMORIA_INVALID_ARGUMENT");
	CHECK_STR(refusal(desk.begin("/api/domains/localhost/regenerate")), "400 MEMORIA_INVALID_ARGUMENT");
	(void)desk.begin("/api/domains/from-url", R"(,"url":"https://Example.com/a?b=1")");
	const Json envelope = desk.finish();
	CHECK_STR(unit_named(envelope, "home-page").at("result").dump(), R"({"title":"example.com の題","httpStatus":200})");
	CHECK_STR(unit_named(envelope, "describe").at("result").dump(), R"({"siteName":"名前","kind":"ブログ"})");
	CHECK_STR(envelope.at("data").at("domain").as_string() + envelope.at("data").at("status").as_string(), "example.comdone");
}

TEST(domain_chain_fails, "ドメインのチェーン: 開けなければ、前の分類を残して失敗にする") {
	Desk desk({});
	desk.run("INSERT INTO domain_catalog (domain, title, site_name, description, status) VALUES ('gone.test', '前の題', '前の名前', '前の概要', 'done')");
	(void)desk.begin("/api/domains/gone.test/regenerate");
	const Json envelope = desk.finish();
	CHECK_STR(status_of(envelope, "home-page"), "failed: page-unavailable");
	CHECK_STR(status_of(envelope, "describe"), "skipped");
	CHECK_STR(desk.text("SELECT title || site_name || status || error FROM domain_catalog"), "前の題前の名前errorHTTP 404");
	CHECK(Desk::eventually([&] { return desk.queue.status().depth == 0; }));
	CHECK_EQ(desk.queue.snapshot().at("history").items().front().at("error").is_null(), true);
}

TEST(domain_llm_failure, "分類の失敗: 初めて見たドメインはページの題を残し、頼まれた分類は行の中身に触らない") {
	Desk desk({ chat_reply("よめない") });
	desk.run("INSERT INTO page_visits (url) VALUES ('https://seen.test/a')");
	(void)desk.begin("/api/domains/recatalog-all");
	CHECK_STR(desk.finish().at("data").at("failed").dump(), "1");
	CHECK_STR(desk.text("SELECT title || '|' || description || '|' || status FROM domain_catalog WHERE domain = 'seen.test'"), "seen.test の題||error");

	Desk asked({ chat_reply("よめない") });
	(void)asked.begin("/api/domains/from-url", R"(,"url":"asked.test")");
	CHECK_STR(status_of(asked.finish(), "describe"), "failed: llm-failed");
	CHECK_STR(asked.text("SELECT (title IS NULL) || (description IS NULL) || status FROM domain_catalog WHERE domain = 'asked.test'"), "11error");
}

TEST(domain_chain_cancel, "ドメインのチェーン: 取り消すと、分類待ちのまま残らない") {
	Desk desk({ "" });
	(void)desk.begin("/api/domains/from-url", R"(,"url":"a.test")");
	CHECK(desk.asked(1));
	desk.cancel();
	CHECK_STR(state_of(desk.finish()), "cancelled");
	CHECK(Desk::eventually([&] { return desk.queue.status().depth == 0; }));
	CHECK_STR(desk.text("SELECT status || error FROM domain_catalog"), "error分類を取り消しました");
}

TEST(domain_sweep_chain, "まとめて分類のチェーン: 10 件ずつの束で進み、開けないものも数える") {
	Desk desk(std::vector<std::string>(12, chat_reply(kSite)));
	desk.run("WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i + 1 FROM n WHERE i < 12) INSERT INTO page_visits (url) SELECT 'https://' || i || '.test/' FROM n;"
		"INSERT INTO page_visits (url) VALUES ('https://1.test/b'), ('https://gone.test/'), ('http://localhost/'), ('https://known.test/'); INSERT INTO domain_catalog (domain, status) VALUES ('known.test', 'done')");
	(void)desk.begin("/api/domains/recatalog-all");
	const Json envelope = desk.finish();
	CHECK_STR(envelope.at("data").dump(), R"({"scannedUrls":16,"uniqueDomains":15,"skippedExisting":1,"skippedHost":1,"remaining":0,"done":12,"failed":1})");
	CHECK_EQ(envelope.at("trace").items().size(), std::size_t{ 5 });
	CHECK_STR(desk.text("SELECT COUNT(*) FROM domain_catalog WHERE status = 'done'"), "13");
}

TEST(application_chain, "アプリの分類のチェーン: 分類して辞書に書き、失敗は行にも残す") {
	Desk desk({ chat_reply(kApplication) });
	(void)desk.begin("/api/activity/applications/a.exe/classify-now");
	const Json envelope = desk.finish();
	CHECK_STR(unit_named(envelope, "judge").at("result").dump(), R"({"kind":"work","name":"エディタ"})");
	CHECK_STR(envelope.at("data").at("application").at("status").as_string(), "done");

	Desk broken({ chat_reply("よめない") });
	(void)broken.begin("/api/activity/applications/a.exe/classify-now");
	const Json failed = broken.finish();
	CHECK_STR(status_of(failed, "judge"), "failed: llm-failed");
	CHECK_STR(status_of(failed, "save"), "skipped");
	CHECK_STR(broken.text("SELECT status || (error <> '') FROM applications"), "error1");
}
