// Domain: memo-and-diary
//ブックマークの保存と要約を、チェーンで始めたときの単位と、残るもの
#include <functional>
#include <latch>
#include <stdexcept>
#include <string>
#include <vector>

#include "bookmarks/bulk_save.hpp"
#include "bookmarks/routes.hpp"
#include "bookmarks/summary_jobs.hpp"
#include "chain_bench.hpp"
#include "net/fetch_error.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kSummary = R"({"summary":"新しい要約","categories":["技術","設計"]})";

struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies = {}) : ChainBench(std::move(replies), { "summarize" }) {
		const bookmarks::SummaryQueue summaries{ [this](std::int64_t id) { bookmarks::enqueue_summary(summary_deps(), static_cast<double>(id)); }, [this] { return queue.status().depth; } };
		const bookmarks::PageFetcher fetch = [this](const std::string& url, const runtime::StopFlag& stop_flag) { return page_of(url, stop_flag); };
		http::Routes routes = bookmarks::routes({
			.database = database, .files = files, .summaries = summaries, .fetch_page = fetch, .chains = chains,
			.enqueue_summary = [this](double id, const chains::WorkPtr& work) { bookmarks::enqueue_summary(summary_deps(), id, work); },
			.remember_page = {}, .latest_word_cloud = {}, .env = [](const char*) { return std::nullopt; },
		});
		http::append(routes, bookmarks::bulk_save_routes({ database, files, summaries, fetch }, chains));
		serve(std::move(routes));
	}
	[[nodiscard]] bookmarks::SummaryDeps summary_deps() { return { database, files, llm, queue, chains }; }
	void add_bookmark(const std::string& more = "") {
		run("INSERT INTO bookmarks (url, title, html_path, status, summary) VALUES ('https://old.test/', '前から', '" + files.save("<p>本文</p>") + "', 'done', " + (more.empty() ? "NULL" : "'" + more + "'") + ")");
	}

	bookmarks::HtmlFiles files{ dir.path() / "html" };
	std::function<bookmarks::FetchedPage(const std::string&, const runtime::StopFlag&)> page_of = [](const std::string& url, const runtime::StopFlag&) -> bookmarks::FetchedPage {
		if (url == "https://pdf.test/") throw net::UnsupportedContent("unsupported content-type: application/pdf");
		if (url == "https://broken.test/") throw std::runtime_error("HTTP 500");
		return { "<p>x</p>", "題名" };
	};
};

std::string refusal(const portus::Reply& reply) {
	return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
}

}

TEST(bookmark_url_chain, "ブックマークのチェーン: URL の先を取って保存し、もうあれば単位を足さない") {
	Desk desk;
	desk.run("INSERT INTO app_settings (key, value) VALUES ('features.bookmarks.auto_summarize', '0')");
	CHECK_STR(refusal(desk.begin("/api/bookmarks/from-url", R"(,"url":"ftp://a.test/")")), "400 MEMORIA_INVALID_ARGUMENT");
	(void)desk.begin("/api/bookmarks/from-url", R"(,"url":" https://new.test/ ")");
	const Json envelope = desk.finish();
	CHECK_STR(envelope.at("data").dump(), R"({"id":1,"title":"題名","duplicate":false})");
	CHECK_STR(unit_named(envelope, "page").at("result").dump(), R"({"title":"題名","bytes":8})");

	Desk known;
	known.add_bookmark();
	(void)known.begin("/api/bookmarks/from-url", R"(,"url":"https://old.test/")");
	const Json same = known.finish();
	CHECK_STR(same.at("data").dump(), R"({"id":1,"title":"前から","duplicate":true})");
	CHECK_EQ(same.at("trace").items().size(), std::size_t{ 1 });
}

TEST(bookmark_url_chain_content, "ブックマークのチェーン: HTML でなければ、やり直せない失敗にする") {
	Desk desk;
	(void)desk.begin("/api/bookmarks/from-url", R"(,"url":"https://pdf.test/")");
	const Json envelope = desk.finish();
	CHECK_STR(status_of(envelope, "page"), "failed: unsupported-content");
	CHECK(!unit_named(envelope, "page").at("error").at("retryable").as_bool());
	CHECK_STR(status_of(envelope, "saved"), "skipped");
}

TEST(bookmark_summary_chain, "要約のチェーン: 本文の長さと、書いた要約が届く。断る相手は 404") {
	Desk desk({ chat_reply(kSummary) });
	desk.add_bookmark("前の要約");
	CHECK_STR(refusal(desk.begin("/api/bookmarks/9/resummarize")), "404 MEMORIA_NOT_FOUND");
	(void)desk.begin("/api/bookmarks/1/resummarize");
	const Json envelope = desk.finish();
	CHECK_STR(envelope.at("data").dump(), R"({"id":1,"summary":"新しい要約","categories":["技術","設計"]})");
	CHECK_EQ(unit_named(envelope, "text").at("result").at("characters").as_number(), 2.0);
	CHECK_STR(desk.text("SELECT status || summary FROM bookmarks"), "done新しい要約");
}

TEST(bookmark_summary_chain_cancel, "要約のチェーン: 取り消すと LLM を打ち切り、前の要約に戻す。無ければ取り消したことを残す") {
	for (const std::string before : { "前の要約", "" }) {
		Desk desk({ "" });
		desk.add_bookmark(before);
		(void)desk.begin("/api/bookmarks/1/resummarize");
		CHECK(desk.asked(1));
		desk.cancel();
		CHECK_STR(state_of(desk.finish()), "cancelled");
		CHECK(Desk::eventually([&] { return desk.queue.status().depth == 0; }));
		CHECK_STR(desk.text("SELECT status || COALESCE(summary, '') || COALESCE(error, '') FROM bookmarks"), before.empty() ? "error要約を取り消しました" : "done前の要約");
	}
}

TEST(bulk_save_chain, "まとめて保存のチェーン: 5 件ずつの束で届き、送った順に並ぶ") {
	Desk desk;
	desk.run("INSERT INTO app_settings (key, value) VALUES ('features.bookmarks.auto_summarize', '0')");
	CHECK_STR(refusal(desk.begin("/api/visits/bookmark", R"(,"urls":"x")")), "400 MEMORIA_INVALID_ARGUMENT");
	(void)desk.begin("/api/dig/1/save", R"(,"urls":["https://1.test/","https://broken.test/","x","https://4.test/","https://5.test/","https://6.test/"])");
	const Json envelope = desk.finish();
	std::string statuses;
	for (const Json& one : envelope.at("data").at("results").items()) statuses += one.at("status").as_string() + " ";
	CHECK_STR(statuses, "queued error skipped queued queued queued ");
	CHECK_STR(envelope.at("data").at("results").items().back().at("url").as_string(), "https://6.test/");
	CHECK_EQ(envelope.at("trace").items().size(), std::size_t{ 3 });
	std::size_t shown = 0;
	for (const Json& unit : envelope.at("trace").items()) shown += unit.at("result").at("results").items().size();
	CHECK_EQ(shown, std::size_t{ 6 });
}

TEST(bulk_save_chain_busy, "まとめて保存のチェーン: ほかの保存が動いていれば断り、取り消すと残りは取りに行かない") {
	Desk desk;
	std::latch started(2);
	desk.page_of = [&](const std::string&, const runtime::StopFlag& flag) -> bookmarks::FetchedPage {
		started.count_down();
		while (!runtime::is_stopped(flag)) std::this_thread::sleep_for(std::chrono::milliseconds(1));
		throw runtime::Stopped{};
	};
	(void)desk.begin("/api/visits/bookmark", R"(,"urls":["https://1.test/","https://2.test/","https://3.test/","https://4.test/","https://5.test/","https://6.test/"])");
	started.wait();
	const portus::Reply busy = desk.call("POST", "/api/visits/bookmark", R"({"ctx":{"chain":"22222222-2222-4222-8222-222222222222","call":"1","unitLimit":256},"urls":[]})");
	CHECK_STR(refusal(busy), "429 CHAIN_BUSY");
	desk.cancel();
	CHECK_STR(state_of(desk.finish()), "cancelled");
	CHECK_STR(desk.text("SELECT COUNT(*) FROM bookmarks"), "0");
}
