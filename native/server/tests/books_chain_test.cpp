// Domain: books
//本の仕事をチェーンで始めたときの単位と、行に残るもの。外の相手はどれもつながらず、LLM だけが答える
#include <atomic>
#include <future>
#include <string>
#include <vector>

#include "books/routes.hpp"
#include "chain_bench.hpp"
#include "chains/number_text.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kGuess = R"({"title":"本","authors":["著者"],"isbn13":null})";
constexpr const char* kNoSources = R"({"enabled":true,"weeklyDay":1,"weeklyHour":8,"watchMinRating":4,"maxWatchTargets":30,"newReleaseLookbackDays":60,"newReleaseLookaheadDays":120,)"
	R"("suggestionCount":12,"rakutenApplicationId":"","sources":{"googleBooks":false,"openbd":false,"ndl":false,"rakuten":false}})";

struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies) : ChainBench(std::move(replies), { "book_bib_lookup", "book_suggest" }) { serve(books::routes(jobs, chains)); }

	void add_book(const std::string& body) { (void)call("POST", "/api/books", body); }

	books::Jobs jobs{ { database, llm, { [](const char*) { return std::optional<std::string>("http://127.0.0.1:9"); }, stop, {} }, chains } };
};

std::string refusal(const portus::Reply& reply) {
	return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
}

}

TEST(chain_number_text, "チェーン: 小数になりうる項目は、整数のときも文字列にする") {
	const Json value = Json::object({ { "a", Json::array({ Json::object({ { "rating", 4.5 }, { "id", 1 } }), Json::object({ { "rating", 4 } }), Json::object({ { "rating", Json() } }) }) } });
	CHECK_STR(chains::numbers_as_text(value, { "rating" }).dump(), R"({"a":[{"rating":"4.5","id":1},{"rating":"4"},{"rating":null}]})");
}

TEST(book_lookup_chain, "本のチェーン: 書誌の相手が答えなければ、次へ順に聞き、LLM の答えを返す") {
	Desk desk({ chat_reply(kGuess) });
	CHECK_STR(refusal(desk.begin("/api/books/lookup", R"(,"query":"")")), "400 MEMORIA_INVALID_ARGUMENT");
	(void)desk.begin("/api/books/lookup", R"(,"query":"本")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	for (const char* unit : { "google", "ndl" }) CHECK_STR(status_of(envelope, unit), "failed: source-unavailable");
	CHECK_EQ(unit_named(envelope, "guess").at("result").at("candidates").as_number(), 1.0);
	CHECK_STR(envelope.at("data").at("match").at("source").as_string(), "llm_inferred");
	CHECK(envelope.at("data").at("warning").as_string().contains("Google Books"));
}

TEST(book_fill_chain, "本のチェーン: 1 冊の空いている項目を埋める。無い本は断る") {
	Desk desk({ chat_reply(kGuess) });
	desk.add_book(R"({"title":"本"})");
	CHECK_STR(refusal(desk.begin("/api/books/9/enrich")), "404 MEMORIA_NOT_FOUND");
	(void)desk.begin("/api/books/1/enrich");
	const Json envelope = desk.finish();
	CHECK_STR(unit_named(envelope, "saved").at("result").dump(), R"({"filled":["著者"]})");
	CHECK_STR(envelope.at("data").at("book").at("authors").dump(), R"(["著者"])");
}

TEST(book_backfill_chain, "本のチェーン: まとめて補うときは 5 冊ずつの束で届き、1 冊ずつの単位は見せない") {
	Desk desk(std::vector<std::string>(7, chat_reply(kGuess)));
	for (int i = 0; i < 7; ++i) desk.add_book(R"({"title":"本"})");
	(void)desk.begin("/api/books/enrich-missing");
	const Json envelope = desk.finish();
	CHECK_EQ(envelope.at("data").at("result").at("targets").as_number(), 7.0);
	CHECK_EQ(envelope.at("data").at("result").at("results").items().size(), std::size_t{ 7 });
	CHECK_EQ(envelope.at("trace").items().size(), std::size_t{ 3 });
	CHECK_STR(desk.text("SELECT COUNT(*) FROM books WHERE authors_json LIKE '%著者%'"), "7");
}

TEST(book_releases_chain, "本のチェーン: 新刊の相手がどれも答えなければ、その束は失敗で、理由は結果に残る") {
	Desk desk({});
	desk.add_book(R"({"title":"良い本","authors":["著者"],"rating":5})");
	(void)desk.begin("/api/books/new-releases/check");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(status_of(envelope, "targets"), "failed: source-unavailable");
	CHECK_EQ(envelope.at("data").at("result").at("checkedTargets").as_number(), 1.0);
	CHECK(!envelope.at("data").at("result").at("errors").items().empty());
}

TEST(book_suggestions_chain, "本のチェーン: LLM の挙げた本を確かめられなければ、前の一覧を残す") {
	Desk desk({ chat_reply(R"([{"title":"挙げた本","author":"著者","reason":"好み"}])") });
	desk.run("INSERT INTO book_suggestions (title, title_key, origin, reason, score, rating, generated_at) VALUES ('前の候補', '前の候補', 'llm', 'x', 1.25, 4.5, '2026-01-01T00:00:00Z')");
	(void)desk.begin("/api/books/suggestions/refresh");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_EQ(unit_named(envelope, "proposals").at("result").at("proposals").as_number(), 1.0);
	CHECK_STR(status_of(envelope, "checked"), "failed: source-unavailable");
	CHECK_STR(status_of(envelope, "llm"), "failed: child-failed");
	const Json& kept = envelope.at("data").at("result").at("suggestions").items().front();
	CHECK_STR(kept.at("title").as_string() + kept.at("score").as_string() + kept.at("rating").as_string(), "前の候補1.254.5");
}

TEST(book_weekly_chain, "本のチェーン: 週の巡回は新刊、薦める本の順に進み、相手の失敗で止まる") {
	Desk quiet({});
	CHECK_EQ(quiet.call("PUT", "/api/books/config", kNoSources).status, 200);
	(void)quiet.begin("/api/books/run-weekly");
	CHECK_STR(quiet.finish().at("data").at("result").at("suggestionCount").dump(), "0");

	Desk desk({});
	desk.add_book(R"({"title":"良い本","authors":["著者"],"rating":5})");
	(void)desk.begin("/api/books/run-weekly");
	const Json envelope = desk.finish();
	CHECK_STR(status_of(envelope, "releases"), "failed: sources-failed");
	CHECK_STR(status_of(envelope, "suggestions"), "skipped");
	CHECK_THROWS(desk.call("POST", "/api/books/run-weekly"));
}

TEST(book_busy, "本のチェーン: 動いている間は、今の口は断り、チェーンは同じ仕事に相乗りする") {
	Desk desk({ "", chat_reply("[]") });
	(void)desk.begin("/api/books/suggestions/refresh");
	CHECK(desk.asked(1));
	CHECK_EQ(desk.call("POST", "/api/books/suggestions/refresh").status, 409);
	const portus::Reply joined = desk.call("POST", "/api/books/suggestions/refresh", R"({"ctx":{"chain":"22222222-2222-4222-8222-222222222222","call":"1","unitLimit":256}})");
	CHECK_STR(state_of(Json::parse(joined.body)), "pending");
	CHECK_EQ(desk.api.requests().size(), std::size_t{ 1 });
	desk.cancel();
	CHECK_STR(state_of(desk.finish()), "cancelled");
}
