// Domain: shopping-search
//買い物の巡回と検索を、チェーンで始めたときの単位と、一覧に残るもの
#include <string>
#include <utility>
#include <vector>

#include "chain_bench.hpp"
#include "outside_network.hpp"
#include "shopping/collector.hpp"
#include "shopping/routes.hpp"
#include "shopping/settings.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kRefresh = "/api/shopping/deals/refresh";
constexpr const char* kSearch = "/api/shopping/search";

//品が 1 つ載ったページ
std::string page(const std::string& price) {
	const std::string text = R"(<script type="application/ld+json">{"@type":"Product","name":"無洗米 5kg","url":"/rice","offers":{"price":")" + price + R"("}}</script>)";
	return "HTTP/1.1 200 OK\r\ncontent-type: text/html; charset=utf-8\r\ncontent-length: " + std::to_string(text.size()) + "\r\nconnection: close\r\n\r\n" + text;
}

struct Desk : ChainBench {
	//店は、id が host の最初の 1 文字。送料は無料
	Desk(std::vector<std::string> replies, const std::vector<std::string>& hosts) : ChainBench(std::move(replies), {}) {
		Json sources = Json::array();
		for (const std::string& host : hosts) {
			sources.push_back(Json::object({ { "id", host.substr(0, 1) }, { "name", host }, { "kind", "sale" }, { "pageUrl", "http://" + host + "/" }, { "searchUrlTemplate", nullptr },
				{ "shippingMode", "free" }, { "flatShippingYen", nullptr }, { "enabled", true } }));
		}
		const Json config = Json::object({ { "defaultsVersion", 2 }, { "enabled", true }, { "refreshHour", 7 }, { "maxItemsPerSource", 6 }, { "sources", std::move(sources) } });
		database.with([&](db::Database& db) { shopping::save_config(db, config); });
		serve(shopping::routes(database, collector, chains));
	}
	~Desk() {
		*stop = true;
		chains.request_stop();
		chains.join();		//仕事が collector を使っている
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	[[nodiscard]] Json digest() { return database.with(shopping::load_digest); }

	shopping::Collector collector{ database, chains, network_to(api.port()) };
};

}

TEST(shopping_refresh_chain, "買い物のチェーン: 届かない店があっても、ほかの店の品を残す") {
	Desk desk({ page("2980") }, { "private.test", "a.test" });
	(void)desk.begin(kRefresh);
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_EQ(envelope.at("data").at("items").as_number(), 1);
	CHECK_STR(envelope.at("data").at("failures").items().front().at("message").as_string(), "URL resolves to a non-public address");
	CHECK_STR(status_of(envelope, "shop"), "failed: shop-unreachable");
	CHECK_STR(status_of(envelope, "save"), "succeeded");
	double price = 0;
	for (const Json& unit : envelope.at("trace").items()) {
		if (unit.at("name").as_string() == "shop" && unit.at("key").as_string() == "a") price = unit.at("result").at("offers").items().front().at("priceYen").as_number();
	}
	CHECK_EQ(price, 2980);
	CHECK_EQ(desk.digest().at("items").items().front().at("priceYen").as_number(), 2980);
}

TEST(shopping_failed_chain, "買い物のチェーン: どの店にも届かなければ、前の一覧を残して失敗にする") {
	Desk desk({}, { "private.test" });
	(void)desk.begin(kRefresh);
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "failed");
	CHECK_STR(status_of(envelope, "save"), "failed: all-failed");
	CHECK(desk.digest().is_null());
}

TEST(shopping_search_chain, "買い物のチェーン: 検索は、一番安い品を答えにする。語が無ければ断る") {
	Desk desk({ page("2980") }, { "a.test" });
	CHECK_EQ(desk.begin(kSearch, R"(,"query":" ")").status, 400);
	(void)desk.begin(kSearch, R"(,"query":" 無洗米 ")");
	const Json data = desk.finish().at("data");
	CHECK_STR(data.at("query").as_string(), "無洗米");
	CHECK_EQ(data.at("winner").at("totalYen").as_number(), 2980);
	CHECK_EQ(static_cast<double>(data.at("offers").items().size()), 1);
	CHECK(desk.digest().is_null());
}

TEST(shopping_shared_search, "買い物のチェーン: 動いている検索と同じ語なら途中から見て、違う語なら断る") {
	Desk desk({ "" }, { "a.test" });
	(void)desk.begin(kSearch, R"(,"query":"米")");
	CHECK(desk.asked(1));
	const auto begin = [&](const std::string& chain, const std::string& query) {
		return Json::parse(desk.call("POST", kSearch, R"({"ctx":{"chain":")" + chain + R"(","call":"1","unitLimit":256},"query":")" + query + "\"}").body);
	};
	CHECK_STR(state_of(begin("22222222-2222-4222-8222-222222222222", "米")), "pending");
	CHECK_STR(begin("33333333-3333-4333-8333-333333333333", "麦").at("error").at("code").as_string(), "CHAIN_BUSY");
	CHECK(!desk.collector.search("麦"));
}
