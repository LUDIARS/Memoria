// Domain: ai-hub
//応答・依頼文・DB の行は native/parity/cases/ai-hub.mjs で Node 版と比べる。ここは、時刻の起動と、わざと変えた所
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "ai_hub/day_material.hpp"
#include "ai_hub/markdown_export.hpp"
#include "ai_hub/reply_text.hpp"
#include "ai_hub/schedule.hpp"
#include "db/shared_database.hpp"
#include "js/date_parse.hpp"
#include "memory_db.hpp"
#include "tabula/connection.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

bool is_due_at(const char* local, std::map<std::string, std::string, std::less<>> settings) {
	return ai_hub::is_due(settings::Values(std::move(settings)), "ai_digest", js::parse_date(local).value());
}

EnvLookup env_of(std::map<std::string, std::string> values) {
	return [values = std::move(values)](const char* name) -> std::optional<std::string> {
		const auto found = values.find(name);
		return found == values.end() ? std::nullopt : std::optional(found->second);
	};
}

}

TEST(ai_hub_due, "AI ハブ: 決めた時刻 (既定は 6 時) の 1 分間に、その日はまだなら始める") {
	CHECK(is_due_at("2026-01-02T06:00:59", {}));
	CHECK(!is_due_at("2026-01-02T06:01:00", {}));
	CHECK(!is_due_at("2026-01-02T05:59:59", {}));
	CHECK(is_due_at("2026-01-02T07:05:00", { { "ai_digest.time", " 7:05 " } }));
	CHECK(is_due_at("2026-01-02T23:59:00", { { "ai_digest.time", "99:99" } }));
	CHECK(is_due_at("2026-01-02T06:00:00", { { "ai_digest.time", "7:5" } }));
	CHECK(is_due_at("2026-01-02T06:00:00", { { "ai_digest.last_date", "2026-01-01" }, { "ai_digest.enabled", "1" } }));
	CHECK(!is_due_at("2026-01-02T06:00:00", { { "ai_digest.last_date", "2026-01-02" } }));
	CHECK(!is_due_at("2026-01-02T06:00:00", { { "ai_digest.enabled", "0" } }));
	CHECK(!is_due_at("2026-01-02T06:00:00", { { "ai_digest.enabled", "" } }));
}

TEST(ai_hub_retry, "AI ハブ: 失敗した回は、10 分おきに、合わせて 3 度まで試す") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	db::SharedDatabase database(std::move(db));
	std::vector<std::int64_t> started;
	std::size_t failures = 2;
	ai_hub::DailyMaking making(database, "ai_digest", [&](std::int64_t started_ms) {
		started.push_back(started_ms);
		if (started.size() <= failures) throw std::runtime_error("no answer");
	});
	const std::int64_t six = js::parse_date("2026-01-02T06:00:00").value();
	const auto run_hour = [&](std::int64_t from) {
		for (int minute = 0; minute < 60; ++minute) {
			try {
				making.run_at(from + minute * std::int64_t{ 60'000 });
			} catch (const std::runtime_error&) {}
		}
	};
	run_hour(six);
	CHECK_EQ(started, (std::vector<std::int64_t>{ six, six, six }));
	failures = 100;
	started.clear();
	run_hour(six + 24 * std::int64_t{ 3'600'000 });
	CHECK_EQ(started.size(), std::size_t{ 3 });
}

TEST(ai_hub_unreadable_reply, "AI ハブ: 題材の無い日 ([]) と、読めない返事を分ける") {
	CHECK(ai_hub::find_json_array("```json\n[]\n```").has_value());
	CHECK(!ai_hub::find_json_array("").has_value());
	CHECK(!ai_hub::find_json_array("すみません、作れませんでした").has_value());
	CHECK(!ai_hub::find_json_array("[{\"title\": ").has_value());
}

TEST(ai_hub_file_name, "AI ハブ: 書き出すファイルの名前を、絵文字の途中で切らない") {
	std::string title;
	for (int i = 0; i < 59; ++i) title += "a";
	const ai_hub::MarkdownFile file = ai_hub::markdown_file(Json::object({ { "id", 1 }, { "title", title + "😀" }, { "for_date", "2026-01-02" } }));
	CHECK_STR(file.name, "2026-01-02-" + title + ".md");
}

TEST(ai_hub_session_log, "AI ハブ: 日付の形でない文字からは、作業の記録のファイルを探さない") {
	db::Database database = testing_support::memory_db();
	db::ensure_all_schemas(database);
	db::SharedDatabase shared(std::move(database));
	CHECK_STR(ai_hub::day_material(shared, env_of({ { "MEMORIA_SESSION_LOG_DIR", "/" } }), "../x").text, "# ../x の作業ログ\n\n## 活動イベント (activity_events, 0 件)\n(イベントなし)");
}

TEST(tabula_connection, "Tabula: 同じ端末の相手と、暗号化した外の相手だけを使う") {
	const auto base = [](std::map<std::string, std::string> values) { return tabula::find_connection(env_of(std::move(values))).base.href(); };
	CHECK_STR(base({ { "MEMORIA_TABULA_URL", "http://localhost:5190/x" } }), "http://localhost:5190/x/");
	CHECK_STR(base({ { "MEMORIA_TABULA_MODE", "shared" }, { "TABULA_URL", "https://t.test" }, { "TABULA_PUBLIC_URL", "https://p.test" } }), "https://t.test/");
	CHECK_THROWS(base({}));
	CHECK_THROWS(base({ { "MEMORIA_TABULA_URL", "https://t.test" } }));
	CHECK_THROWS(base({ { "MEMORIA_TABULA_URL", "http://localhost/?q" }, { "MEMORIA_TABULA_MODE", "" } }));
	CHECK_THROWS(base({ { "MEMORIA_TABULA_MODE", "shared" }, { "TABULA_URL", "http://t.test" }, { "TABULA_PUBLIC_URL", "https://p.test" } }));
	CHECK_THROWS(base({ { "MEMORIA_TABULA_MODE", "shared" }, { "TABULA_URL", "https://t.test" } }));
	CHECK_STR(tabula::local_browser_path("a b/&"), "/tabula/#workspace=local&page=a+b%2F%26");
}
