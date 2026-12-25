// Domain: native-foundation
#pragma once
//テスト用: 口をチェーンで始めて、終わりの封筒と、残ったものを確かめる台。
//LLM は、決めた返事を順に返す偽の相手 (空文字列は、返事をしないまま待たせる)
#include <atomic>
#include <chrono>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "canned_server.hpp"
#include "chains/ledger.hpp"
#include "db/shared_database.hpp"
#include "http/route_table.hpp"
#include "jobs/fifo_queue.hpp"
#include "llm/runner.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "settings/store.hpp"

namespace memoria::server::testing_support {

inline std::string canned_json(const portus::Json& body, int status = 200) {
	const std::string text = body.dump();
	return "HTTP/1.1 " + std::to_string(status) + " X\r\ncontent-type: application/json\r\ncontent-length: " + std::to_string(text.size()) + "\r\nconnection: close\r\n\r\n" + text;
}

//LLM の返事
inline std::string chat_reply(const std::string& text) {
	using portus::Json;
	return canned_json(Json::object({ { "choices", Json::array({ Json::object({ { "message", Json::object({ { "content", text } }) } }) }) } }));
}

//Thread-safety: thread-compatible
class ChainBench {
public:
	static constexpr const char* kChain = "11111111-1111-4111-8111-111111111111";

	//gamma_tasks は、偽の LLM に聞く仕事の名前 (llm.<名前>.provider)
	ChainBench(std::vector<std::string> replies, const std::vector<std::string>& gamma_tasks) : api(std::move(replies)), llm(runner_options()) {
		run("INSERT INTO app_settings (key, value) VALUES ('llm.gamma.base_url', 'http://127.0.0.1:" + std::to_string(api.port()) + "/v1')");
		for (const std::string& task : gamma_tasks) run("INSERT INTO app_settings (key, value) VALUES ('llm." + task + ".provider', 'gamma')");
	}
	~ChainBench() {
		*stop = true;
		chains.request_stop();
		queue.request_stop();
		queue.join();
		chains.join();
	}
	ChainBench(const ChainBench&) = delete;
	ChainBench& operator=(const ChainBench&) = delete;

	//経路を入れて、台帳を動かし始める。1 度だけ
	void serve(http::Routes routes) {
		table = std::move(routes);
		chains.start();
	}

	void run(const std::string& sql) {
		database.with([&](db::Database& db) { db.exec(sql); });
	}
	[[nodiscard]] std::string text(const char* sql) {
		return database.with([&](db::Database& db) { return scalar_text(db, sql); });
	}

	//今の口として、この端末の画面から頼む
	[[nodiscard]] portus::Reply call(std::string_view method, const std::string& path, const std::string& body = "") const {
		const portus::Router router(table, { .strict_paths = true });
		const auto match = router.match(method, path);
		portus::RequestContext ctx;
		ctx.method = method;
		ctx.path = path;
		ctx.remote_addr = "127.0.0.1";
		ctx.headers.add("host", "127.0.0.1:1");
		ctx.headers.add("content-type", "application/json");
		ctx.params = match->params;
		ctx.raw_query = match->raw_query;
		ctx.body = body;
		return match->def->handler(ctx);
	}
	//チェーンで始める。more は ctx の後ろに足す項目 (コンマから書く)
	portus::Reply begin(const std::string& path, const std::string& more = "") const {
		return call("POST", path, std::string(R"({"ctx":{"chain":")") + kChain + R"(","call":"1","unitLimit":256})" + more + "}");
	}
	void cancel() {
		(void)chains.cancel(true, { kChain, "1", "stop-1", "user" });
	}
	//終わるまで待った封筒
	[[nodiscard]] portus::Json finish() {
		portus::Json envelope;
		const bool is_done = eventually([&] {
			envelope = portus::Json::parse(chains.read(true, { kChain, "1", 0 }).body);
			return envelope.at("chainState").as_string() != "pending";
		});
		return is_done ? envelope : portus::Json();
	}
	//偽の LLM に、count 件目の頼みが届くまで待つ
	[[nodiscard]] bool asked(std::size_t count) {
		return eventually([&] { return api.requests().size() >= count; });
	}

	template <class F>
	static bool eventually(F&& is_done) {
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
		while (!is_done()) {
			if (std::chrono::steady_clock::now() > deadline) return false;
			std::this_thread::sleep_for(std::chrono::milliseconds(2));
		}
		return true;
	}

	std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
	runtime::TempDir dir{ "memoria-chain-bench" };
	db::SharedDatabase database{ filled() };
	CannedServer api;
	llm::Runner llm;
	chains::Ledger chains{ dir.path(), portus::Logger{} };
	jobs::FifoQueue queue{ portus::Logger{} };
	http::Routes table;

private:
	static db::Database filled() {
		db::Database db = memory_db();
		db::ensure_all_schemas(db);
		return db;
	}
	llm::RunnerOptions runner_options() {
		llm::RunnerOptions out;
		out.config = [this] { return llm::load_config(database.with(settings::load), [](const char*) { return std::nullopt; }); };
		out.stop = stop;
		return out;
	}
};

inline portus::Json unit_named(const portus::Json& envelope, std::string_view name) {
	for (const portus::Json& unit : envelope.at("trace").items()) {
		if (unit.at("name").as_string() == name) return unit;
	}
	return portus::Json();
}

inline std::string state_of(const portus::Json& envelope) {
	return envelope.at("chainState").as_string();
}

//"succeeded"、失敗なら "failed: <種類>"
inline std::string status_of(const portus::Json& envelope, std::string_view name) {
	const portus::Json unit = unit_named(envelope, name);
	const std::string& kind = unit.at("error").at("kind").as_string();
	return unit.at("status").as_string() + (kind.empty() ? "" : ": " + kind);
}

}
