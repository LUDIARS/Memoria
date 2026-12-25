// Domain: release-watch
//見張りの巡回を、チェーンで始めたときの単位と、一覧に残るもの
#include <string>
#include <utility>
#include <vector>

#include "chain_bench.hpp"
#include "outside_network.hpp"
#include "release_watch/collector.hpp"
#include "release_watch/routes.hpp"
#include "release_watch/settings.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kRefresh = "/api/release-watch/refresh";

//版が 2.0、1.0 の順に並ぶフィード。説明が短いと版のページも読みに行くので、長くしておく
std::string feed() {
	std::string text = "<rss><channel>";
	for (const char* version : { "2.0", "1.0" }) text += std::string("<item><title>") + version + "</title><link>http://a.test/" + version + "</link><description>" + version + " の変更点" + std::string(300, 'x') + "</description></item>";
	text += "</channel></rss>";
	return "HTTP/1.1 200 OK\r\ncontent-length: " + std::to_string(text.size()) + "\r\nconnection: close\r\n\r\n" + text;
}

struct Desk : ChainBench {
	//見張る相手は、id が host の最初の 1 文字のフィード。フィードと LLM の返事は、replies から順に返る
	Desk(std::vector<std::string> replies, const std::vector<std::string>& hosts) : ChainBench(std::move(replies), { "release_summarize" }) {
		Json sources = Json::array();
		for (const std::string& host : hosts) {
			sources.push_back(Json::object({ { "id", host.substr(0, 1) }, { "name", host }, { "kind", "rss" }, { "url", "http://" + host + "/" }, { "notesUrlTemplate", nullptr }, { "includePattern", nullptr }, { "enabled", true } }));
		}
		const Json config = Json::object({ { "defaultsVersion", 1 }, { "enabled", true }, { "refreshHour", 6 }, { "versionsPerSource", 5 }, { "sources", std::move(sources) } });
		database.with([&](db::Database& db) { release_watch::save_config(db, config); });
		serve(release_watch::routes(database, collector, chains));
	}
	~Desk() {
		*stop = true;
		chains.request_stop();
		chains.join();		//仕事が collector を使っている
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	[[nodiscard]] Json digest() { return database.with(release_watch::load_digest); }
	//"2.0=要約 1.0=要約"
	[[nodiscard]] std::string entries(std::size_t row) {
		std::string out;
		const Json sources = digest().at("sources");
		for (const Json& entry : sources.items().at(row).at("entries").items()) out += (out.empty() ? "" : " ") + entry.at("version").as_string() + "=" + entry.at("summaryJa").as_string();
		return out;
	}

	release_watch::Collector collector{ database, chains, { .env = [](const char*) { return std::nullopt; }, .llm = llm, .stop = {}, .network = network_to(api.port()) } };
};

}

TEST(release_refresh_chain, "更新の監視のチェーン: 届かない相手があっても、ほかの相手の版を 1 つずつまとめて終える") {
	Desk desk({ feed(), chat_reply("二の要約"), chat_reply("一の要約") }, { "private.test", "a.test" });
	(void)desk.begin(kRefresh);
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK(envelope.at("data").at("date").is_string());
	CHECK_EQ(envelope.at("data").at("unreachable").as_number(), 1);
	CHECK_EQ(envelope.at("data").at("summarized").as_number(), 2);
	CHECK_STR(status_of(envelope, "source"), "failed: source-unreachable");
	CHECK_STR(status_of(envelope, "summarize"), "succeeded");
	CHECK_STR(desk.digest().at("sources").items().front().at("error").as_string(), "URL resolves to a non-public address");
	CHECK_STR(desk.entries(1), "2.0=二の要約 1.0=一の要約");
}

TEST(release_retry_chain, "更新の監視のチェーン: まとめられなかった版だけを、次の巡回でもう一度頼む") {
	Desk desk({ feed(), chat_reply("二の要約"), canned_json(Json::object({}), 500), feed(), chat_reply("一の要約") }, { "a.test" });
	(void)desk.collector.refresh();
	CHECK_STR(desk.entries(0), "2.0=二の要約 1.0=（要約に失敗。 次回の巡回で再試行）");
	(void)desk.begin(kRefresh, R"(,"source":"a")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_EQ(envelope.at("data").at("summarized").as_number(), 1);
	CHECK_STR(desk.entries(0), "2.0=二の要約 1.0=一の要約");
	CHECK(desk.digest().at("sources").items().front().at("error").is_null());
}

TEST(release_cancel_chain, "更新の監視のチェーン: 取り消しても、済んだ要約は残る。日付は進まないので、毎日の巡回がもう一度動く") {
	Desk desk({ feed(), chat_reply("二の要約"), "" }, { "a.test" });
	(void)desk.begin(kRefresh);
	CHECK(desk.asked(3));
	desk.cancel();
	CHECK_STR(state_of(desk.finish()), "cancelled");
	CHECK_STR(desk.entries(0), "2.0=二の要約");
	CHECK(desk.digest().at("date").is_null());
	CHECK(ChainBench::eventually([&] { return !desk.collector.is_busy(); }));
}

TEST(release_refusal_chain, "更新の監視のチェーン: 設定に無い相手は断る") {
	Desk desk({}, { "a.test" });
	CHECK_EQ(desk.begin(kRefresh, R"(,"source":"b")").status, 404);
	CHECK(desk.digest().is_null());
}
