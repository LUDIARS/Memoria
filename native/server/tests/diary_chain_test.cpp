// Domain: memo-and-diary
//日記・週報・GitHub の鍵の確かめを、チェーンで始めたときの単位と、行に残るもの
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "chain_bench.hpp"
#include "diary/routes.hpp"
#include "test.hpp"

using namespace memoria::server;
using namespace memoria::server::testing_support;
using portus::Json;

namespace {

//GitHub は、つながらない番地にする。日記と週報で、同じ列を使う
struct Desk : ChainBench {
	explicit Desk(std::vector<std::string> replies) : ChainBench(std::move(replies), { "diary_work", "diary_highlights", "diary_weekly" }) {
		run("INSERT INTO visit_events (url, domain, visited_at) VALUES ('https://r.test/', 'r.test', '2026-03-07 03:00:00')");
		const EnvLookup env = [](const char* name) -> std::optional<std::string> {
			return std::string_view(name) == "MEMORIA_GITHUB_API_BASE" ? std::optional<std::string>("http://127.0.0.1:9") : std::nullopt;
		};
		const diary::DiaryDeps deps{ database, entries, llm, chains, queue, env, [](const push::Notice&) {} };
		serve(diary::routes(deps, deps));
	}

	diary::Entries entries{ dir.path() };
};

constexpr const char* kGithubSettings = "INSERT INTO diary_settings (key, value) VALUES ('github_user', 'someone'), ('github_token', 'dummy'); "
	"INSERT INTO repo_watch (provider, owner, name, html_url) VALUES ('github', 'a', 'b', 'x')";

}

TEST(diary_chain_day, "日記のチェーン: 段ごとの結果と、書き上がった日記が届く") {
	Desk desk({ chat_reply("設計をした\nWORK_MINUTES: 90"), chat_reply("よく進んだ") });
	CHECK_EQ(desk.begin("/api/diary/2026-03-07/generate", R"(,"improve":"短く")").status, 200);
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK_STR(envelope.at("data").at("highlights").as_string(), "よく進んだ");
	CHECK_EQ(envelope.at("data").at("workMinutes").as_number(), 90.0);
	CHECK_STR(unit_named(envelope, "work").at("result").at("workContent").as_string(), "設計をした");
	CHECK_EQ(unit_named(envelope, "github-commits").at("result").at("commits").as_number(), 0.0);
	CHECK_STR(desk.text("SELECT status || work_minutes FROM diary_entries WHERE date = '2026-03-07'"), "done90");
	CHECK(desk.api.requests().front().find("短く") != std::string::npos);
	CHECK_EQ(desk.begin("/api/diary/2026-3-7/generate").status, 400);
	CHECK_EQ(desk.begin("/api/diary/2026-03-08/generate", R"(,"improve":3)").status, 400);
}

TEST(diary_chain_without_github, "日記と週報のチェーン: GitHub に届かなくても、コミット無しで書き上げる") {
	Desk desk({ chat_reply("本文"), chat_reply("見どころ") });
	desk.run(kGithubSettings);
	(void)desk.begin("/api/diary/2026-03-07/generate");
	const Json day = desk.finish();
	CHECK_STR(state_of(day), "succeeded");
	CHECK_STR(status_of(day, "github-commits"), "failed: github-unavailable");

	Desk weekly({ chat_reply("まとめ") });
	weekly.run(kGithubSettings);
	(void)weekly.begin("/api/weekly/2026-03-07/generate");
	const Json week = weekly.finish();
	CHECK_STR(state_of(week), "succeeded");
	CHECK_STR(week.at("data").at("weekStart").as_string(), "2026-03-02");
	CHECK_STR(status_of(week, "github-commits"), "failed: github-unavailable");
	CHECK_EQ(unit_named(week, "week-totals").at("result").at("visits").as_number(), 1.0);
	CHECK(weekly.text("SELECT status || summary FROM weekly_reports").find("GitHub に届かなかった") != std::string::npos);
}

TEST(diary_chain_llm_fails, "日記のチェーン: 作業内容を書けなければ、見どころは飛ばし、理由は行にだけ残す") {
	Desk desk({ canned_json(Json("secret"), 500) });
	(void)desk.begin("/api/diary/2026-03-07/generate");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "failed");
	CHECK_STR(status_of(envelope, "diary-day"), "failed: child-failed");
	CHECK_STR(status_of(envelope, "work"), "failed: llm-failed");
	CHECK_STR(status_of(envelope, "highlights"), "skipped");
	CHECK(envelope.dump().find("secret") == std::string::npos);
	CHECK(desk.text("SELECT status || error FROM diary_entries").starts_with("error[work] "));
}

TEST(diary_chain_cancel, "日記と週報のチェーン: 取り消すと、前に書き上がっていたものはそのまま読め、作成中のまま残さない") {
	for (const bool was_done : { true, false }) {
		Desk desk({ "" });
		if (was_done) desk.run("INSERT INTO diary_entries (date, status, summary) VALUES ('2026-03-07', 'done', '前の日記')");
		(void)desk.begin("/api/diary/2026-03-07/generate");
		CHECK(desk.asked(1));
		desk.cancel();
		CHECK_STR(state_of(desk.finish()), "cancelled");
		CHECK(Desk::eventually([&] { return desk.queue.status().depth == 0; }));
		CHECK_STR(desk.text("SELECT status || COALESCE(summary, '') || COALESCE(error, '') FROM diary_entries"), was_done ? "done前の日記" : "error作成を取り消しました");
	}
	Desk weekly({ "" });
	(void)weekly.begin("/api/weekly/2026-03-07/generate");
	CHECK(weekly.asked(1));
	weekly.cancel();
	CHECK_STR(state_of(weekly.finish()), "cancelled");
	CHECK(Desk::eventually([&] { return weekly.queue.status().depth == 0; }));
	CHECK_STR(weekly.text("SELECT status || error FROM weekly_reports"), "error作成を取り消しました");
}

TEST(diary_chain_token, "GitHub の鍵の確かめのチェーン: 問い合わせごとに分かれ、届かなくても答えを返す") {
	Desk desk({});
	desk.run(kGithubSettings);
	(void)desk.begin("/api/diary/test-github");
	const Json envelope = desk.finish();
	CHECK_STR(state_of(envelope), "succeeded");
	CHECK(!envelope.at("data").at("ok").as_bool());
	CHECK_EQ(envelope.at("data").at("probes").items().size(), std::size_t{ 3 });
	CHECK_STR(status_of(envelope, "public-profile"), "failed: github-unavailable");
	CHECK(envelope.dump().find("dummy") == std::string::npos);
}
