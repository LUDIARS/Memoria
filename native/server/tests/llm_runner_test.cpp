// Domain: ai-hub
//CLI や API に何が届くかは native/parity/llm.mjs で Node 版と比べる。ここは、止め方・同時の呼び出し・上限・秘密の扱い
#include "llm/runner.hpp"

#include <atomic>
#include <chrono>
#include <concepts>
#include <filesystem>
#include <thread>

#include <portus/event_loop.hpp>
#include <portus/http.hpp>

#include "llm/chat_api.hpp"
#include "llm/run_cli.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

//同じ PC の空いた番地で待つ、偽の LLM の API
class FakeApi {
public:
	explicit FakeApi(portus::Handler handler) : server_(loop_, options(std::move(handler))), port_(server_.listen(0)), thread_([this] { loop_.run(); }) {}
	~FakeApi() {
		loop_.stop();
		thread_.join();
		server_.close();
	}
	std::string base() const { return "http://127.0.0.1:" + std::to_string(port_) + "/v1"; }

private:
	static portus::HttpServerOptions options(portus::Handler handler) {
		portus::HttpServerOptions out;
		out.routes = { portus::RouteDef("POST", "/v1/chat/completions", std::move(handler)) };
		return out;
	}

	portus::EventLoop loop_;
	portus::HttpServer server_;
	int port_;
	std::thread thread_;
};

llm::Config config_with(std::map<std::string, std::string, std::less<>> values) {
	return llm::load_config(settings::Values(std::move(values)), [](const char*) { return std::nullopt; });
}

template <std::invocable F>
std::string message_of(F&& fn) {
	try {
		return "(返事) " + std::string(fn());
	} catch (const std::exception& error) {
		return error.what();
	}
}

template <std::invocable F>
bool is_stopped_by(F&& fn) {
	try {
		(void)fn();
	} catch (const runtime::Stopped&) {
		return true;
	}
	return false;
}

}

TEST(chat_api_key, "LLM の API: 相手が鍵を写して返しても、失敗の文に残さない") {
	const FakeApi api([](portus::RequestContext& ctx) { return portus::Reply(401, "bad key: " + ctx.headers.get("authorization")); });
	const std::string message = message_of([&] {
		return llm::call_chat_api({ .label = "Gamma", .base_url = api.base(), .api_key = "dummy-key", .model = "m", .prompt = "p", .max_tokens = {}, .timeout_ms = 5000, .stop = {} });
	});
	CHECK_STR(message, "Gamma 401: bad key: Bearer ***");
}

TEST(chat_api_stop, "LLM の API: 停止の印が立つと、返事を待たずに抜ける") {
	std::atomic<bool> has_arrived{ false };
	const FakeApi api([&](portus::RequestContext& ctx) {
		has_arrived = true;
		while (!ctx.client_disconnected()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
		return portus::Reply(200);
	});
	const auto stop = std::make_shared<std::atomic<bool>>(false);
	std::thread stopper([&] {
		while (!has_arrived) std::this_thread::sleep_for(std::chrono::milliseconds(5));
		*stop = true;
	});
	CHECK(is_stopped_by([&] {
		return llm::call_chat_api({ .label = "Gamma", .base_url = api.base(), .api_key = "", .model = "m", .prompt = "p", .max_tokens = {}, .timeout_ms = 30'000, .stop = stop });
	}));
	stopper.join();
}

TEST(runner_concurrent, "LLM: いくつものスレッドから同時に頼める") {
	const FakeApi api([](portus::RequestContext& ctx) {
		const std::string prompt = Json::parse(ctx.body).at("messages").items().front().at("content").as_string();
		return portus::Reply(Json::object({ { "choices", Json::array({ Json::object({ { "message", Json::object({ { "content", "re:" + prompt } }) } }) }) } }));
	});
	llm::Runner runner({ .config = [&] { return config_with({ { "llm.dig.provider", "gamma" }, { "llm.gamma.base_url", api.base() } }); }, .stop = {}, .log = {} });
	std::atomic<int> right{ 0 };
	std::vector<std::thread> callers;
	for (int i = 0; i < 4; ++i) {
		callers.emplace_back([&, prompt = std::to_string(i)] {
			for (int j = 0; j < 5; ++j) right += runner.run({ .task = llm::Task::dig, .prompt = prompt, .tools = {} }) == "re:" + prompt ? 1 : 0;
		});
	}
	for (std::thread& caller : callers) caller.join();
	CHECK_EQ(right.load(), 20);
}

TEST(summary_budget, "要約: 1 分に 10 回まで。古い分は 1 分で数えなくなる") {
	std::int64_t now = 1'000'000;
	llm::TextSummarizer summarizer({}, [&] { return now; });
	const auto attempt = [&] { return message_of([&] { return summarizer.run({ .provider = "codex", .model = "m", .bin = "never", .base_url = "", .prompt = "p", .timeout_ms = 1 }, {}); }); };
	for (int i = 0; i < 10; ++i) CHECK_STR(attempt(), "tool-less summary provider unsupported: codex");
	CHECK_STR(attempt(), "summary budget exhausted; retry later");
	now += 59'999;
	CHECK_STR(attempt(), "summary budget exhausted; retry later");
	now += 1;
	CHECK_STR(attempt(), "tool-less summary provider unsupported: codex");
}

TEST(summary_environment, "要約: 親の鍵や設定を子プロセスへ渡さない") {
	const auto env = llm::text_summary_environment({ { "MEMORIA_SUMMARY_CLAUDE_TOKEN", "dummy" }, { "HOME", "/privileged" }, { "MEMORIA_ADMIN_TOKEN", "x" }, { "NODE_OPTIONS", "x" }, { "PATH", "/runtime" } }, "/isolated");
	for (const auto& [name, value] : env) CHECK(value == "/isolated" || value == "/runtime" || (name == "CLAUDE_CODE_OAUTH_TOKEN" && value == "dummy"));
	CHECK_STR(lapilli::process::env_get(env, "HOME").value_or(""), "/isolated");
	CHECK_THROWS(llm::text_summary_environment({}, "/isolated"));
}

TEST(temp_dir, "一時ディレクトリ: 使い終わると中身ごと消える") {
	std::filesystem::path path;
	{
		const runtime::TempDir dir("memoria-test-");
		path = dir.path();
		CHECK(std::filesystem::create_directory(path / "inner"));
#ifndef _WIN32
		CHECK((std::filesystem::status(path).permissions() & std::filesystem::perms::all) == std::filesystem::perms::owner_all);
#endif
	}
	CHECK(!std::filesystem::exists(path));
}

#ifndef _WIN32

namespace {

llm::CliRequest shell(std::string script, int timeout_ms = 30'000) {
	return { .provider = llm::Provider::gemini, .bin = "/bin/sh", .args = { "-c", std::move(script) }, .prompt = "依頼文", .timeout_ms = timeout_ms, .env = { { "PATH", "/usr/bin:/bin" } }, .cwd = {}, .max_output_bytes = {}, .stop = {} };
}

}

TEST(run_cli_tree, "CLI: 時間切れでは孫のプロセスまで止め、出力を掴んだままの孫を待ち続けない") {
	const auto started = std::chrono::steady_clock::now();
	CHECK_STR(message_of([] { return llm::run_cli(shell("sleep 30 & sleep 30", 300)); }), "gemini CLI timed out after 300ms");
	CHECK(std::chrono::steady_clock::now() - started < std::chrono::seconds(10));
}

TEST(run_cli_stop, "CLI: 停止の印が立つと抜ける") {
	llm::CliRequest request = shell("sleep 30");
	const auto stop = std::make_shared<std::atomic<bool>>(false);
	request.stop = stop;
	std::thread stopper([&] {
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
		*stop = true;
	});
	CHECK(is_stopped_by([&] { return llm::run_cli(request); }));
	stopper.join();
}

TEST(run_cli_unread_prompt, "CLI: 依頼文を読まずに終わった CLI は、その終わり方で判断する") {
	llm::CliRequest request = shell("echo 認証が要ります >&2; exit 4");
	request.prompt = std::string(1024 * 1024, 'x');
	CHECK_STR(message_of([&] { return llm::run_cli(request); }), "gemini CLI exited 4: 認証が要ります\n");
}

TEST(run_cli_limit, "CLI: 標準出力と標準エラーの合計が上限を超えたら失敗にする") {
	llm::CliRequest request = shell("printf 12345; printf 67890 >&2");
	request.max_output_bytes = 10;
	CHECK_STR(message_of([&] { return llm::run_cli(request); }), "(返事) 12345");
	request.max_output_bytes = 9;
	CHECK_STR(message_of([&] { return llm::run_cli(request); }), "gemini CLI output limit exceeded");
}

#endif
