// Domain: llm-observatory
//応答・DB の行は native/parity/cases/llm-usage.mjs で、同じ記録を Node 版と読んで比べる。ここは、わざと変えた所と、作りにくい境目。金額は Node 版で実際に出した値
#include "llm_usage/sync.hpp"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <thread>

#include "llm_usage/dashboard.hpp"
#include "llm_usage/log_files.hpp"
#include "llm_usage/logs.hpp"
#include "llm_usage/price.hpp"
#include "llm_usage/store.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

constexpr double kNoCutoff = -std::numeric_limits<double>::infinity();

class TemporaryHome {
public:
	TemporaryHome() : path_(std::filesystem::temp_directory_path() / ("memoria-usage-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
		std::filesystem::create_directories(path_);
	}
	~TemporaryHome() {
		std::error_code ignored;
		std::filesystem::remove_all(path_, ignored);
	}
	TemporaryHome(const TemporaryHome&) = delete;
	TemporaryHome& operator=(const TemporaryHome&) = delete;

	std::string write(const std::string& name, const std::string& text) const {
		const std::filesystem::path file = path_ / name;
		std::filesystem::create_directories(file.parent_path());
		std::ofstream(file, std::ios::binary) << text;
		return file.string();
	}
	[[nodiscard]] EnvLookup env() const {
		return [home = path_.string()](const char* name) -> std::optional<std::string> {
			return std::string(name) == "HOME" || std::string(name) == "USERPROFILE" ? std::optional(home) : std::nullopt;
		};
	}

private:
	std::filesystem::path path_;
};

std::string claude_row(const std::string& id, int output) {
	return R"({"sessionId":"s","timestamp":"2026-01-02T03:04:05Z","message":{"id":")" + id + R"(","model":"claude-opus-5-5","usage":{"input_tokens":10,"output_tokens":)" + std::to_string(output) + "}}}";
}

Json wait_for(llm_usage::UsageSync& sync) {
	for (;;) {
		Json status = sync.status();
		if (status.at("state").as_string() != "running") return status;
		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}
}

}

TEST(usage_model_ids, "使用量: モデルの名前から、日付・地域・文脈の印だけを外す") {
	const auto claude = [](const char* id) { return llm_usage::plain_model_id(llm_usage::kClaudeCode, id); };
	const auto codex = [](const char* id) { return llm_usage::plain_model_id(llm_usage::kCodexCli, id); };
	CHECK_STR(claude(" US.Anthropic.Claude-Sonnet-4-5-20250929-v1:0 "), "claude-sonnet-4-5");
	CHECK_STR(claude("claude-opus-5-5[1m]"), "claude-opus-5-5");
	CHECK_STR(claude("a[x][1m]"), "a[x]");
	CHECK_STR(claude("x-v1:"), "x-v1:");
	CHECK_STR(claude("-v12"), "");
	CHECK_STR(claude("europe.anthropic.x"), "europe.anthropic.x");
	CHECK_STR(claude("opus"), "opus");
	CHECK_STR(codex("openai/gpt-5.5-2026-01-02"), "gpt-5.5");
	CHECK_STR(codex("5.3-codex"), "gpt-5.3-codex");
	CHECK_STR(codex(""), "");
}

TEST(usage_costs, "使用量: 期限の分からない書き込みは 5 分の値段、値段の無いモデルは 0 ドルにしない") {
	const llm_usage::Tokens tokens{ .input = 1234, .cache_read = 98765, .cache_write_5m = 100, .cache_write_1h = 200, .cache_write_unknown = 300, .output = 4321 };
	const llm_usage::Cost claude = llm_usage::estimate_cost(llm_usage::kClaudeCode, "claude-opus-5-5", tokens);
	CHECK_EQ(claude.usd.value(), 0.11470899999999999);
	CHECK_EQ(claude.parts.value().cache_write, 0.0036);
	CHECK(!llm_usage::estimate_cost(llm_usage::kClaudeCode, "opus", tokens).usd);
	const llm_usage::Cost codex = llm_usage::estimate_cost(llm_usage::kCodexCli, "gpt-5.6-terra", tokens);
	CHECK(codex.usd && !codex.codex_credits);
}

TEST(usage_partial_lines, "使用量: 壊れた行・書きかけの行・大きすぎる行があっても、ほかの行を読む") {
	const TemporaryHome home;
	const std::string path = home.write("s.jsonl", "{broken\n" + claude_row("a", 5) + "\r\n" + std::string(65 * 1024 * 1024, 'x') + "\n" + claude_row("a", 9) + "\n" + claude_row("b", 1) + "\n{\"message\":{\"id\":\"c\"");
	const llm_usage::ParsedLog log = llm_usage::read_claude_log(path, kNoCutoff, nullptr);
	CHECK_EQ(log.responses.size(), 2u);
	CHECK_EQ(log.responses[0].tokens.output, 9);
	CHECK(log.responses[0].is_origin);
	CHECK_THROWS(llm_usage::read_claude_log(path + "x", kNoCutoff, nullptr));
}

TEST(usage_line_separators, "使用量: 本文に行区切りの文字 (U+2028) があっても、その行を 1 行として読む") {
	const TemporaryHome home;
	std::string row = claude_row("a", 5);
	row.insert(1, "\"note\":\"一\u2028二\u2029三\",");
	const llm_usage::ParsedLog log = llm_usage::read_claude_log(home.write("s.jsonl", row + "\n" + claude_row("b", 1)), kNoCutoff, nullptr);
	CHECK_EQ(log.responses.size(), 2u);
}

TEST(usage_import_twice, "使用量: 同じ記録と、その写しを何度読んでも、金額は増えない") {
	const TemporaryHome home;
	const std::string text = claude_row("a", 5) + "\n" + claude_row("b", 7);
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	std::filesystem::file_time_type modified = std::filesystem::file_time_type::clock::now();
	for (const char* const name : { "copy.jsonl", "s.jsonl", "copy.jsonl", "s.jsonl" }) {
		const std::string path = home.write(name, text);
		modified += std::chrono::seconds(1);		//続けて書くと、時計の刻みが粗い Windows では前と同じ時刻になる
		std::filesystem::last_write_time(path, modified);
		const llm_usage::LogFile file = llm_usage::look_at(path, llm_usage::kClaudeCode).value();
		CHECK(!llm_usage::is_current(db, file));
		(void)llm_usage::import_log(db, file, llm_usage::read_log(file, kNoCutoff, nullptr), "x");
		CHECK(llm_usage::is_current(db, file));
	}
	CHECK_EQ(testing_support::scalar_int(db, "SELECT COUNT(*) FROM llm_usage_responses WHERE is_origin = 1 AND source_path LIKE '%s.jsonl'"), 2);
	CHECK_STR(testing_support::scalar_text(db, "SELECT CAST(SUM(output_tokens) AS TEXT) FROM llm_usage_responses"), "12");
	CHECK_EQ(llm_usage::reprice(db), 0u);
}

TEST(usage_iso_weeks, "使用量: 年をまたぐ週は ISO の決まりで数える") {
	CHECK_STR(llm_usage::iso_week("2024-12-30"), "2025-W01");
	CHECK_STR(llm_usage::iso_week("2027-01-03"), "2026-W53");
	CHECK_STR(llm_usage::iso_week("2026-01-05"), "2026-W02");
	CHECK_STR(llm_usage::iso_week("x"), "NaN-WNaN");
}

TEST(usage_sync_runs_once, "使用量: 重ねて頼んでも 1 つしか動かず、止めれば途中でも終わる") {
	const TemporaryHome home;
	for (int i = 0; i < 50; ++i) (void)home.write(".claude/projects/p/" + std::to_string(i) + ".jsonl", claude_row("m" + std::to_string(i), i));
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	db::SharedDatabase shared(std::move(db));
	const auto stop = std::make_shared<std::atomic<bool>>(false);
	const runtime::TempDir ledger_dir("memoria-test");
	chains::Ledger ledger(ledger_dir.path(), portus::Logger{});
	llm_usage::UsageSync sync({ shared, home.env(), ledger, [] { return llm::Config{}; }, stop, portus::Logger() });
	CHECK_STR(sync.status().at("state").as_string(), "idle");
	const Json first = sync.start();
	CHECK_STR(first.at("state").as_string(), "running");
	CHECK_STR(sync.start().at("startedAt").as_string(), first.at("startedAt").as_string());
	const Json done = wait_for(sync);
	CHECK_STR(done.at("state").as_string(), "complete");
	CHECK_EQ(done.at("result").at("scannedSources").as_number(), 50);
	CHECK_EQ(done.at("result").at("failedSources").as_number(), 0);
	(void)sync.start();
	*stop = true;
	ledger.request_stop();
	sync.stop();
	CHECK(sync.start().at("state").as_string() != "idle");
}
