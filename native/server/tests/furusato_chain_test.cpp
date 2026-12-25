// Domain: furusato-gifts
//返礼品の提案を、チェーンで作ったときの単位と、残る行
#include <string>
#include <vector>

#include "chain_bench.hpp"
#include "furusato/gift_app.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kSuggest = "/plugins/furusato-nozei/api/suggest";

struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies) : ChainBench(std::move(replies), { "plugin_llm" }) { serve(app.routes()); }
	~Desk() {
		*stop = true;
		chains.request_stop();
		app.stop();
		chains.join();
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	std::string saved() { return text("SELECT group_concat(body_md, '/') FROM plugin_furusato_nozei_suggestions"); }

	furusato::GiftApp app{ { .database = database, .llm = llm, .chains = chains, .announce = {}, .record_donation = [](db::Database&, double) {}, .log = {} } };
};

}

TEST(furusato_suggest_chain, "ふるさと納税のチェーン: 枠を先に見せ、書けた提案を残す") {
	Desk desk({ chat_reply(" 米がおすすめ ") });
	(void)desk.begin(kSuggest, R"(,"year":2026)");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_EQ(unit_named(envelope, "material").at("result").at("gifts").as_number(), 0);
	CHECK_STR(envelope.at("data").at("suggestion").at("body_md").as_string(), "米がおすすめ");
	CHECK_STR(desk.saved(), "米がおすすめ");
}

TEST(furusato_suggest_empty, "ふるさと納税のチェーン: 空の返事は失敗にして、残さない") {
	Desk desk({ chat_reply("  ") });
	(void)desk.begin(kSuggest);
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "failed");
	CHECK_STR(status_of(envelope, "material"), "succeeded");
	CHECK_STR(status_of(envelope, "compose").substr(0, 7), "failed:");
	CHECK_STR(desk.saved(), "");
}
