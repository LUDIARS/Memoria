// Domain: discord-integration
//Discord への投稿をチェーンで頼んだとき。つながった Bot での投稿は native/parity/cases/discord-posts.mjs
#include <stdexcept>

#include "chain_bench.hpp"
#include "discord/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

struct Desk : ChainBench {
	Desk() : ChainBench({}, {}) { serve(discord::routes(database, bot, nothing, chains)); }

	static std::optional<std::string> nothing(const char*) { return std::nullopt; }

	discord::Bot bot{ {
		.database = database, .llm = llm, .chains = chains, .env = nothing, .stop = stop, .log = {}, .record = {}, .list_tasks = {}, .count_due_tasks = {},
		.recommendations = {}, .books = {}, .announce_books = {}, .find_digest = {}, .find_diary = {},
	} };
};

std::string refusal(const portus::Reply& reply) {
	return std::to_string(reply.status) + " " + Json::parse(reply.body).at("error").at("code").as_string();
}

}

TEST(discord_chain, "Discord のチェーン: Bot がつながっていなければ、投稿は not-ready で失敗し、おすすめは始めない") {
	Desk desk;
	CHECK_STR(refusal(desk.begin("/api/discord/announce", R"(,"text":" ")")), "400 MEMORIA_INVALID_ARGUMENT");
	CHECK_STR(refusal(desk.begin("/api/discord/recommend/post-now")), "409 MEMORIA_NOT_CONFIGURED");
	(void)desk.begin("/api/discord/announce", R"(,"text":"知らせ")");
	CHECK_STR(status_of(desk.finish(), "message"), "failed: not-ready");
	CHECK_EQ(desk.call("POST", "/api/discord/announce", R"({"text":"知らせ"})").status, 409);
}
