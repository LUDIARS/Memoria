// Domain: feed-ingestion
//ディグとワードクラウドを、チェーンで始めたときの単位と、行に残るもの
#include <latch>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "bookmarks/store.hpp"
#include "chain_bench.hpp"
#include "dig/routes.hpp"
#include "dig/store.hpp"
#include "test.hpp"
#include "word_clouds/routes.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kFound = R"({"summary":"まとめ","sources":[{"url":"https://a.test/","title":"A","snippet":"s","topics":["x"]}]})";
constexpr const char* kSeen = R"({"ai_overview":"概要","results":[{"url":"https://b.test/","title":"B","snippet":"s"}]})";
constexpr const char* kWords = R"({"summary":"雲","words":[{"word":"設計","weight":80.4},{"word":"雑音","weight":3,"kept":false}]})";

//検索ページは、つながらない番地にする
struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies) : ChainBench(std::move(replies), { "dig", "dig_preview", "cloud_extract", "cloud_validate" }) {
		http::Routes routes = dig::routes({ database, llm, chains, queue, { "http://127.0.0.1:9", "http://127.0.0.1:9" }, [](const push::Notice&) {} });
		http::append(routes, word_clouds::routes({
			.clouds = { database, llm, chains, queue },
			.sources = { .bookmarks = [](db::Database&, const std::optional<std::string>&, int) { return Json::array(); }, .bookmark = bookmarks::find, .dig_session = dig::find },
			.page_text = [](const Json&) { return "本文"; },
		}));
		serve(std::move(routes));
	}
};

}

TEST(dig_chain, "ディグのチェーン: 番号が先に届き、検索が駄目でも、下見と本調査で終わる") {
	Desk desk({ chat_reply(kFound), chat_reply(kSeen) });
	desk.run("INSERT INTO app_settings (key, value) VALUES ('x', 'y')");
	(void)desk.begin("/api/dig", R"(,"query":"調べる","theme":"t")");
	const Json envelope = desk.finish();
	CHECK_EQ(unit_named(envelope, "session").at("result").at("id").as_number(), 1.0);
	CHECK_STR(status_of(envelope, "search-page"), "failed: search-unavailable");
	//下見と本調査は同時に聞くので、どちらがどちらの返事を受けるかは決まらない
	const bool is_swapped = state_of(envelope) == "failed";
	CHECK_STR(status_of(envelope, "research"), is_swapped ? "failed: llm-failed" : "succeeded");
	CHECK_STR(desk.text("SELECT status FROM dig_sessions"), is_swapped ? "error" : "done");
	CHECK_EQ(desk.begin("/api/dig", R"(,"query":"")").status, 400);
}

TEST(dig_chain_cancel, "ディグのチェーン: 取り消すと、行は作成中のまま残らず、列も次へ進む") {
	Desk desk({ "", "" });
	(void)desk.begin("/api/dig", R"(,"query":"調べる")");
	CHECK(desk.asked(2));
	desk.cancel();
	CHECK_STR(state_of(desk.finish()), "cancelled");
	CHECK_STR(desk.text("SELECT status || error FROM dig_sessions"), "error調査を取り消しました");
	CHECK(Desk::eventually([&] { return desk.queue.status().depth == 0; }));
}

TEST(dig_chain_waits_turn, "ディグのチェーン: 本調査だけが列の順番を待ち、待つ間の取り消しはすぐ終わる") {
	Desk desk({ chat_reply(kSeen) });
	std::latch finish(1);
	desk.queue.enqueue(Json::object({ { "kind", "other" } }), [&] { finish.wait(); });
	(void)desk.begin("/api/dig", R"(,"query":"調べる")");
	Json envelope;
	CHECK(Desk::eventually([&] {
		envelope = Json::parse(desk.chains.read(true, { Desk::kChain, "1", 0 }).body);
		return status_of(envelope, "preview") == "succeeded";
	}));
	CHECK_STR(status_of(envelope, "research"), "accepted");
	const auto seen = desk.chains.watch(true, "dig-session", "1");		//画面は、行の番号で探す
	CHECK_STR(seen ? seen->chain : "", Desk::kChain);
	desk.cancel();
	CHECK_STR(state_of(desk.finish()), "cancelled");
	finish.count_down();
	CHECK(Desk::eventually([&] { return desk.queue.status().depth == 0; }));
	CHECK_EQ(desk.api.requests().size(), std::size_t{ 1 });
}

TEST(cloud_chain, "ワードクラウドのチェーン: 材料の数と語が届き、材料が無ければ断る") {
	Desk desk({ chat_reply(kWords) });
	desk.run("INSERT INTO bookmarks (url, title, html_path) VALUES ('https://a.test/', '題', '')");
	const auto refusal = [&](const std::string& path, const std::string& more) {
		const portus::Reply reply = desk.begin(path, more);
		return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
	};
	CHECK_STR(refusal("/api/wordcloud", R"(,"origin":"x")"), "400 MEMORIA_INVALID_ARGUMENT");
	CHECK_STR(refusal("/api/wordcloud", R"(,"origin":"bookmarks")"), "409 MEMORIA_CONFLICT");
	CHECK_STR(refusal("/api/wordcloud", R"(,"origin":"dig","digId":9)"), "404 MEMORIA_NOT_FOUND");
	CHECK_STR(refusal("/api/bookmarks/9/wordcloud", ""), "404 MEMORIA_NOT_FOUND");
	CHECK_EQ(desk.call("POST", "/api/wordcloud", R"({"origin":"bookmarks"})").status, 400);

	(void)desk.begin("/api/bookmarks/1/wordcloud");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_EQ(unit_named(envelope, "documents").at("result").at("documents").as_number(), 1.0);
	CHECK_EQ(unit_named(envelope, "words").at("result").at("kept").as_number(), 1.0);
	CHECK_EQ(envelope.at("data").at("words").items().front().at("weight").as_number(), 80.0);
	CHECK_STR(desk.text("SELECT status FROM word_clouds"), "done");
}

TEST(cloud_chain_word, "語の確かめのチェーン: 読めない返事は失敗にし、今の口では「関係なし」のまま") {
	Desk desk({ chat_reply("よめない"), chat_reply("よめない") });
	(void)desk.begin("/api/wordcloud/validate-word", R"(,"word":"a","context":"b")");
	CHECK_STR(status_of(desk.finish(), "judge"), "failed: reply-unreadable");
	CHECK_STR(desk.call("POST", "/api/wordcloud/validate-word", R"({"word":"a","context":"b"})").body, R"({"related":false,"reason":"parse error"})");
}
