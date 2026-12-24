// Domain: feed-ingestion
//フィードの記事・行・依頼文は native/parity/cases/rss.mjs で Node 版と比べる。ここは、日付と XML の境目と、裏の仕事の扱い
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "canned_server.hpp"
#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "memory_db.hpp"
#include "net/fetch_error.hpp"
#include "rss/background.hpp"
#include "rss/discover.hpp"
#include "rss/fetch_feed.hpp"
#include "rss/parse_feed.hpp"
#include "rss/prompts.hpp"
#include "test.hpp"
#include "xml/loose_parser.hpp"

using namespace memoria::server;
using namespace std::chrono_literals;

namespace {

std::string iso(std::string_view text) {
	const std::optional<std::int64_t> at = js::parse_date(text);
	return at ? js::iso_string(static_cast<double>(*at)) : "(読めない)";
}

std::string error_of(std::string_view xml) {
	try {
		(void)xml::parse_loose(xml);
		return "";
	} catch (const std::exception& error) {
		return error.what();
	}
}

std::string repeated(std::string_view text, std::size_t count) {
	std::string out;
	for (std::size_t i = 0; i < count; ++i) out += text;
	return out;
}

std::string response(const std::string& body) {
	return "HTTP/1.1 200 OK\r\ncontent-length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

//どの名前も公開のアドレスとして引き、テスト用の相手へつなぐ
net::PublicNetwork network_to(int port) {
	return {
		.lookup = [](const std::string&) { return std::vector{ *net::parse_ip_address("198.51.100.7") }; },
		.connect = [port](const net::IpAddress&, int, const net::Patience& patience) { return net::connect_to(*net::parse_ip_address("127.0.0.1"), port, patience); },
	};
}

}

//期待値は Node 版の new Date(文字列).toISOString()
TEST(date_loose_forms, "日付: フィードに出てくるいろいろな書き方") {
	CHECK_STR(iso("Fri, 02 Jan 2026 03:04:05 +0900"), "2026-01-01T18:04:05.000Z");
	CHECK_STR(iso("Fri, 2 Jan 26 3:04 EST"), "2026-01-02T08:04:00.000Z");
	CHECK_STR(iso("2026/1/2 3:04 PM GMT"), "2026-01-02T15:04:00.000Z");
	CHECK_STR(iso("Fri Jan 02 2026 03:04:05 GMT+0900 (日本標準時)"), "2026-01-01T18:04:05.000Z");
	CHECK_STR(iso("Tue, 31 Feb 2026 00:00:00 Z"), "2026-03-03T00:00:00.000Z");
	CHECK_STR(iso("2026-01-02"), "2026-01-02T00:00:00.000Z");
	CHECK_STR(iso("2026-01-02T03:04:05.1239+09:00"), "2026-01-01T18:04:05.123Z");
	CHECK_STR(iso("12/31/99 GMT"), "1999-12-31T00:00:00.000Z");
	CHECK_STR(iso("+275760-09-13T00:00:00Z"), "+275760-09-13T00:00:00.000Z");
	for (const char* bad : { "", "x", "2026年1月2日", "Fri, 02 Jan 2026 03:04:05 JST", "2026-01-02T24:01Z", "+275760-09-13T00:00:00.001Z", "13/12/99 GMT" }) CHECK_STR(iso(bad), "(読めない)");
}

//期待値は Node 版の fast-xml-parser の結果
TEST(xml_loose, "XML: 名前空間・CDATA・属性・閉じ忘れ") {
	const xml::Node root = xml::parse_loose("<a:r x:k=' 1 ' xmlns:x='2' bare><b> 一 <!-- x -->二 <c/> 三 </b><d>外<![CDATA[ <内> ]]></d><e>&amp;&own;</e><f>開いたまま<g>x</g>");
	const xml::Node* r = root.only("r");
	CHECK(r != nullptr && r->attribute("k") && *r->attribute("k") == "1" && !r->attribute("bare") && !r->attribute("x"));
	if (!r) return;
	CHECK_STR(r->only("b")->text(), "一 二三");
	CHECK_STR(r->only("d")->text(), " <内> ");
	CHECK_STR(r->only("e")->text(), "&amp;&own;");
	CHECK(!r->only("e")->has_parts());
	CHECK_STR(r->only("f")->text(), "開いたまま");
	CHECK(r->only("nothing") == nullptr && r->all("nothing").empty());
}

TEST(xml_refused, "XML: 読めない形と、深すぎる入れ子") {
	CHECK_STR(error_of(repeated("<a>", 101)), "");
	CHECK_STR(error_of(repeated("<a>", 102)), "Maximum nested tags exceeded");
	CHECK_STR(error_of("<!DOCTYPE x [<!ENTITY e SYSTEM \"file:///x\">]><a/>"), "External entities are not supported");
	CHECK_STR(error_of("<!DOCTYPE x ["), "Unclosed DOCTYPE");
	CHECK_STR(error_of("</a><b>"), "Cannot read properties of undefined (reading 'addChild')");
	CHECK_STR(error_of("<a b='>"), "Cannot read properties of undefined (reading 'tagName')");
}

//閉じない札を、見つけるたびに終わりまで探し直すと終わらなくなる
TEST(rss_hostile, "RSS: 閉じない札の並んだ大きな入力でも、すぐに終わる") {
	constexpr std::size_t kCount = 100'000;
	const net::WebUrl site = *net::parse_web_url("https://a.test/");
	for (const char* part : { "<img ", "<nav", "<style", "<script>", "<link ", "a=\"b' ", "&#x3042", "<title", "<!-- ", "src=\"" }) {
		const std::string text = repeated(part, kCount);
		CHECK_EQ(rss::parse_feed("<rss><channel><item><title><![CDATA[" + text + "]]></title><description><![CDATA[" + text + "]]></description><x/></item></channel></rss>").articles.size(), std::size_t{ 1 });
		CHECK(!rss::summary_prompt(portus::Json::object({ { "title", "t" } }), text).empty());
		(void)rss::find_feeds(text, site);
	}
}

TEST(rss_fetch_limits, "RSS: 大きすぎるフィードと、公開でない行き先を断る") {
	testing_support::CannedServer server({ response(std::string(5 * 1024 * 1024 + 1, ' ')), "HTTP/1.1 302 Found\r\nlocation: http://127.0.0.1/\r\n\r\n", response("\xEF\xBB\xBF<a>\xFF</a>") });
	const net::PublicNetwork network = network_to(server.port());
	const auto fetch = [&] { return rss::fetch_feed("http://a.test/", 10s, {}, network); };
	try {
		(void)fetch();
		CHECK(false);
	} catch (const net::FetchError& error) {
		CHECK_STR(error.what(), "feed too large (over 5242880 bytes)");
	}
	CHECK_THROWS(fetch());
	CHECK_STR(fetch(), "<a>\uFFFD</a>");
	const auto stopping = std::make_shared<std::atomic<bool>>(true);
	bool is_interrupted = false;
	try {
		(void)rss::fetch_feed("http://a.test/", 10s, stopping, network);
	} catch (const runtime::Stopped&) {
		is_interrupted = true;		//失敗として行に残さない
	}
	CHECK(is_interrupted);
	CHECK(!rss::is_fetchable(*net::parse_web_url("http://user:pass@10.0.0.1/")));
	CHECK(rss::is_fetchable(*net::parse_web_url("http://user:pass@a.test/"), network.lookup));
}

namespace {

//返事をしない LLM と、記事の入った DB
struct Fixture {
	explicit Fixture(std::vector<std::string> replies) : server(std::move(replies)), database(make_database(server.port())) {}

	static db::Database make_database(int port) {
		db::Database db = testing_support::memory_db();
		db::ensure_all_schemas(db);
		db.exec("INSERT INTO app_settings (key, value) VALUES ('llm.rss_score.provider', 'gamma'), ('llm.gamma.base_url', 'http://127.0.0.1:" + std::to_string(port) + "/v1')");
		db.exec("INSERT INTO rss_interests (label, prompt) VALUES ('x', 'y')");
		db.exec("INSERT INTO rss_feeds (id, url) VALUES (1, 'http://127.0.0.1/')");
		db.exec("INSERT INTO rss_articles (feed_id, guid, url, title) VALUES (1, 'a', '', 'a'), (1, 'b', '', 'b'), (1, 'c', '', 'c')");
		return db;
	}
	[[nodiscard]] double waiting() {
		return database.with([](db::Database& db) { return db::select_one(db, "SELECT COUNT(*) AS n FROM rss_articles WHERE ai_status = 'pending'").at("n").as_number(); });
	}

	testing_support::CannedServer server;
	db::SharedDatabase database;
	std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
	llm::Runner llm{ { .config = [this] { return llm::load_config(database.with(settings::load), [](const char*) { return std::nullopt; }); }, .stop = stop, .log = {} } };
	rss::Editor editor{ { .database = database, .llm = llm, .fetch_page = {}, .stop = stop, .log = {} } };
	rss::Collector collector{ { .database = database, .editor = editor, .notify = {}, .stop = stop, .log = {} } };
	rss::Background background{ { database, collector, stop, {} } };
};

void wait_until(const std::function<bool()>& is_done) {
	while (!is_done()) std::this_thread::sleep_for(1ms);
}

}

TEST(rss_scores_once, "RSS: 重ねて頼まれても、同じ記事は 1 度だけ採点する") {
	const std::string reply = response(R"({"choices":[{"message":{"content":"{\"score\":1}"}}]})");
	Fixture fixture({ reply, reply, reply });
	for (int i = 0; i < 5; ++i) fixture.background.score_soon(1);
	wait_until([&] { return fixture.waiting() == 0; });
	fixture.background.stop();
	CHECK_EQ(fixture.server.requests().size(), std::size_t{ 3 });
}

TEST(rss_interrupted, "RSS: 本体が終わるときに途中だった採点は、失敗にせず待ちのまま残す") {
	Fixture fixture({ "" });
	fixture.background.score_soon(3);
	wait_until([&] { return !fixture.server.requests().empty(); });
	*fixture.stop = true;
	fixture.background.stop();
	CHECK_EQ(fixture.waiting(), 3.0);
}
