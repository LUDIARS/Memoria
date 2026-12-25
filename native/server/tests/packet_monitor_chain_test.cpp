// Domain: network-monitor
//通信の記録の、まとめ・識別・中身の読み取りを、チェーンで始めたときの単位と答え
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <memoria/shared/path_text.hpp>

#include "chain_bench.hpp"
#include "packet_monitor/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

constexpr const char* kIdentify = "/api/packet-monitor/identify-with-ai";

struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies = {}) : ChainBench(std::move(replies), { "endpoint_identify" }) { serve(monitor.routes()); }
	~Desk() {
		*stop = true;
		chains.request_stop();
		queue.request_stop();
		chains.join();		//仕事が monitor を使っている
	}
	Desk(const Desk&) = delete;
	Desk& operator=(const Desk&) = delete;

	void add_adapter(const std::string& name, const std::string& meta) {
		std::filesystem::create_directories(logs() / name);
		std::ofstream(logs() / name / "meta.json") << meta;
	}
	[[nodiscard]] std::filesystem::path logs() const { return dir.path() / "logs"; }
	[[nodiscard]] std::optional<std::string> env(std::string_view name) const {
		if (name == "MEMORIA_PACKETMON_LOG_ROOT") return memoria::shared::utf8_from_path(logs());
		if (name == "MEMORIA_TSHARK_BIN") return memoria::shared::utf8_from_path(dir.path() / "not-a-program");
		return name == "PATH" ? std::nullopt : std::optional<std::string>("");
	}

	packet_monitor::Monitor monitor{ {
		.data_dir = dir.path(), .env = [this](const char* name) { return env(name); }, .llm = llm, .analysis_queue = queue, .chains = chains, .stop = stop, .log = {},
		.read_connections = [](double) { return packet_monitor::ConnectionSnapshot{}; }, .reverse_lookup = [](const std::string&) { return std::string(); },
	} };
};

}

TEST(packet_identify_chain, "通信の記録のチェーン: 相手が何かを推し量る。確かさは文字列で返す") {
	Desk desk({ chat_reply(R"({"name":"公開 DNS","confidence":0.9,"reasoning":"番地"})") });
	CHECK_EQ(desk.begin(kIdentify).status, 400);
	(void)desk.begin(kIdentify, R"(,"target":"8.8.8.8")");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(envelope.at("data").at("name").as_string() + envelope.at("data").at("confidence").as_string(), "公開 DNS0.9");
}

TEST(packet_identify_failed, "通信の記録のチェーン: LLM が使えないか、読めない返事なら、「分からない」ではなく失敗にする") {
	Desk unreadable({ chat_reply("分かりません") });
	(void)unreadable.begin("/api/packet-monitor/identify-process", R"(,"process":"x.exe")");
	CHECK_STR(status_of(unreadable.finish(), "judge"), "failed: unreadable-answer");
	Desk broken({ canned_json(Json::object({}), 500) });
	(void)broken.begin(kIdentify, R"(,"target":"x")");
	CHECK_STR(status_of(broken.finish(), "judge"), "failed: llm-failed");
}

TEST(packet_inspect_failed, "通信の記録のチェーン: tshark を動かせなければ失敗にする。今の口は、理由を item に入れて返す") {
	Desk desk;
	std::ofstream(desk.dir.path() / "not-a-program") << "";
	CHECK_EQ(desk.begin("/api/packet-monitor/inspect", R"(,"target":"a b","adapter_index":1)").status, 400);
	(void)desk.begin("/api/packet-monitor/inspect", R"(,"target":"a.test","adapter_index":1)");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "failed");
	CHECK(status_of(envelope, "capture").starts_with("failed: tshark-"));
	const Json item = Json::parse(desk.call("POST", "/api/packet-monitor/inspect", R"({"target":"b.test","adapter_index":1})").body).at("item");
	CHECK(item.at("error").is_string());
}

TEST(packet_summary_chain, "通信の記録のチェーン: 差し込み口ごとの単位で届く。記録の置き場が無ければ、理由だけを返す") {
	Desk desk;
	(void)desk.begin("/api/packet-monitor/summary");
	CHECK(!desk.finish().at("data").at("available").as_bool());

	Desk filled;
	filled.add_adapter("a", R"({"Index":3,"Friendly":"有線"})");
	filled.add_adapter("b", R"({"Index":4})");
	(void)filled.begin("/api/packet-monitor/summary", R"(,"resolve_ptr":"0")");
	const Json envelope = filled.finish();
	CHECK_EQ(envelope.at("data").at("adapters").as_number(), 2);
	CHECK_EQ(envelope.at("trace").items().size(), std::size_t{ 4 });
	CHECK(unit_named(envelope, "adapter").at("result").at("adapter_index").is_number());
}

TEST(packet_key_with_percent, "通信の記録: 「%」を含む宛先も、登録したとおりに外せる") {
	Desk desk;
	(void)desk.call("POST", "/api/packet-monitor/registered", R"({"key":"100%25 の宛先"})");
	CHECK_STR(desk.call("DELETE", "/api/packet-monitor/registered/100%2525%20%E3%81%AE%E5%AE%9B%E5%85%88").body, R"({"ok":true})");
}
