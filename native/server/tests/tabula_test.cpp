// Domain: tabula-integration
//応答と、相手に届く要求は native/parity/cases/{tabula,personality,tendentia}.mjs、ページの読み方は native/parity/page-samples.mjs で Node 版と比べる。
//ここは、重なった頼みと、わざと変えた所
#include <atomic>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "db/shared_database.hpp"
#include "memory_db.hpp"
#include "personality/share_token.hpp"
#include "tabula/bookmark_document.hpp"
#include "tabula/saved_page.hpp"
#include "tabula/text_notes.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

db::Database current_db() {
	db::Database database = testing_support::memory_db();
	db::ensure_all_schemas(database);
	return database;
}

tabula::TextNote note() {
	return { "e-1", "題名", "本文", "tool" };
}

}

TEST(tabula_same_note, "Tabula: 同じ external_id の頼みが重なっても、文書は 1 つだけ作る") {
	db::SharedDatabase database(current_db());
	std::atomic<int> imports = 0;
	std::atomic<int> created = 0;
	tabula::TextNotes notes(database, [&](const tabula::Document&) {
		++imports;
		std::this_thread::sleep_for(std::chrono::milliseconds(30));
		return Json::object({ { "note", Json::object({ { "id", "n" } }) }, { "url", "/tabula/#x" } });
	});
	std::vector<std::thread> threads;
	for (int i = 0; i < 6; ++i) {
		threads.emplace_back([&] {
			const Json result = notes.add(note());
			if (result.at("created").as_bool()) ++created;
			CHECK_STR(result.at("note").at("id").as_string(), "n");
		});
	}
	for (std::thread& one : threads) one.join();
	CHECK_EQ(imports.load(), 1);
	CHECK_EQ(created.load(), 1);
}

TEST(tabula_failed_note, "Tabula: 失敗した頼みは残さず、次の頼みでやり直す") {
	db::SharedDatabase database(current_db());
	bool is_down = true;
	tabula::TextNotes notes(database, [&](const tabula::Document&) -> Json {
		if (is_down) throw std::runtime_error("down");
		return Json::object({ { "note", Json::object({ { "id", "n" } }) }, { "url", "u" } });
	});
	CHECK_THROWS(notes.add(note()));
	is_down = false;
	CHECK(notes.add(note()).at("created").as_bool());
	CHECK(!notes.add(note()).at("created").as_bool());
}

TEST(tabula_todo, "Tabula: Notion のチェック欄は、印の付いたものだけを済みにする") {
	const tabula::SavedPage page = tabula::read_notion_page(
		R"(<div data-block-id="1" class="notion-to_do-block"><input type="checkbox">まだ</div><div data-block-id="2" class="notion-to_do-block"><input type="checkbox" checked>済み</div>)");
	CHECK_STR(page.parts.dump(), R"([{"kind":"todo","text":"まだ","checked":false},{"kind":"todo","text":"済み","checked":true}])");
}

TEST(tabula_bookmark, "Tabula: 保存したページの本文は、Markdown の記号を打ち消して写す") {
	const Json bookmark = Json::object({ { "url", "u" }, { "title", "t" }, { "memo", "" }, { "summary", nullptr } });
	const tabula::Document document = tabula::bookmark_document(bookmark, "<main><h1># 題</h1><p>a*b</p><script>x</script></main>");
	CHECK_STR(document.elements.items().back().at("text").as_string(), "\\# 題\na\\*b");
}

TEST(personality_token, "性格の傾向の鍵: 発行し直すと前のものは使えず、期限が来れば使えない") {
	constexpr std::int64_t kNow = 1'767'225'600'000;
	constexpr std::int64_t kLifetime = 30LL * 24 * 60 * 60 * 1000;
	db::Database db = current_db();
	const std::string first = personality::issue_token(db, kNow).at("token").as_string();
	const std::string second = personality::issue_token(db, kNow).at("token").as_string();
	CHECK_EQ(second.size(), 43U);
	CHECK(!personality::is_valid_token(db, first, kNow));
	CHECK(personality::is_valid_token(db, second, kNow + kLifetime - 1));
	CHECK(!personality::is_valid_token(db, second, kNow + kLifetime));
	CHECK(!personality::is_valid_token(db, "", kNow));
	personality::revoke_token(db);
	CHECK(!personality::is_valid_token(db, second, kNow));
}
