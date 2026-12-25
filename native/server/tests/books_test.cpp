// Domain: books
//応答は native/parity/cases/books.mjs、題名や記録のファイルの読み方は native/parity/book-samples.mjs で Node 版と比べる。
//ここは、時刻で動く所と、Discord の段が使う口と、重なったとき。期待する値は Node 版で出したもの
#include <atomic>
#include <future>
#include <string>

#include "books/import.hpp"
#include "books/names.hpp"
#include "books/new_releases.hpp"
#include "books/releases.hpp"
#include "books/shelf.hpp"
#include "books/single_flight.hpp"
#include "books/suggest.hpp"
#include "books/weekly.hpp"
#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

std::int64_t at(const char* local) {
	return js::parse_date(local).value();
}

books::Candidate book(const std::string& title, const std::string& author, const std::string& published_on) {
	books::Candidate out;
	out.title = title;
	out.authors = { author };
	out.published_on = published_on;
	out.source = "ndl";
	return out;
}

db::Database opened() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

}

TEST(books_week, "本: 決めた曜日の時刻を過ぎたら、その週に 1 度だけ巡回する。失敗したら 6 時間おき") {
	books::Config config;		//月曜の 8 時
	CHECK_STR(books::week_of(config, at("2026-12-20T23:59:00")), "2026-12-14");
	CHECK_STR(books::week_of(config, at("2026-12-21T00:00:00")), "2026-12-21");
	CHECK(!books::is_weekly_due(config, "2026-12-14", at("2026-12-21T07:59:59"), 0));
	CHECK(books::is_weekly_due(config, "2026-12-14", at("2026-12-21T08:00:00"), 0));
	CHECK(books::is_weekly_due(config, "2026-12-14", at("2026-12-22T00:00:00"), 0));
	CHECK(!books::is_weekly_due(config, "2026-12-21", at("2026-12-27T23:00:00"), 0));
	CHECK(books::is_weekly_due(config, std::nullopt, at("2026-12-27T23:00:00"), 0));
	CHECK(!books::is_weekly_due(config, std::nullopt, at("2026-12-22T14:59:59"), at("2026-12-22T09:00:00")));
	CHECK(books::is_weekly_due(config, std::nullopt, at("2026-12-22T15:00:00"), at("2026-12-22T09:00:00")));
	config.is_enabled = false;
	CHECK(!books::is_weekly_due(config, std::nullopt, at("2026-12-22T15:00:00"), 0));
}

TEST(books_only_new, "本: 発売日の幅の両端の日までを新刊とする。著者の名前の空白は見ない") {
	books::Config config;
	const std::int64_t now = at("2026-12-20T15:00:00");
	const std::string oldest = js::local_date_shifted(now, -60);
	const std::string newest = js::local_date_shifted(now, 120);
	const std::vector<books::Candidate> found = books::only_new({
		book("幅の初め", "山田太郎", oldest), book("幅の前", "山田太郎", js::local_date_shifted(now, -61)), book("幅の終わり", "山田 太郎 (編)", newest), book("幅の後", "山田太郎", js::local_date_shifted(now, 121)),
		book("月だけ", "山田太郎", "2026-11"), book("年だけ", "山田太郎", "2026"), book("別の人", "田中", oldest), book("持っている本", "山田太郎", oldest), book("幅の 初め!", "山田太郎", newest),
	}, { books::WatchKind::author, "山田 太郎", 1, 5 }, config, { books::title_key("持っている本") }, now);
	std::string titles;
	for (const books::Candidate& one : found) titles += one.title + "/";
	CHECK_STR(titles, "幅の終わり/月だけ/幅の初め/");
}

TEST(books_drafts, "本: 同じ本は点の高い根拠を残し、持っている本と薦めない本は出さない") {
	const auto draft = [](const std::string& title, books::Origin origin, double score) { return books::Draft{ book(title, "a", "2026"), origin, "", score }; };
	const std::vector<books::Draft> best = books::best_drafts({
		draft("本 1", books::Origin::google_rating, 0.7), draft("本 2", books::Origin::rakuten_ranking, 1.1), draft("本1", books::Origin::llm, 1.1), draft("本 3", books::Origin::llm, 1.3), draft("本 4", books::Origin::llm, 1.2),
		draft("本 5", books::Origin::llm, 0.1), draft("!", books::Origin::llm, 9),
	}, { "本3" }, { "本4" }, 2);
	CHECK_EQ(best.size(), 2u);
	CHECK_STR(best.at(0).candidate.title + "/" + best.at(1).candidate.title, "本1/本 2");
}

TEST(books_isbn, "本: 10 桁の ISBN は 13 桁に直す。途中に X のあるものは ISBN ではない") {
	CHECK_STR(books::normalize_isbn13("4-06-521234-X").value_or("-"), "9784065212349");
	CHECK_STR(books::normalize_isbn13("40652X2340").value_or("-"), "-");
}

TEST(books_import_reminder, "本: 取り込みの催促は、最後の取り込みか催促から 1 年たったら") {
	db::Database db = opened();
	const std::int64_t now = at("2026-12-20T12:00:00");
	CHECK(books::should_remind_import(db, now));
	books::mark_import_reminded(db, now);
	CHECK(!books::should_remind_import(db, now));
	CHECK(!books::should_remind_import(db, at("2027-12-19T23:00:00")));
	CHECK(books::should_remind_import(db, at("2027-12-20T00:00:00")));
	(void)books::import_records(db, books::read_records("Title\n本", books::RecordFormat::automatic), at("2027-06-01T12:00:00"));
	CHECK(!books::should_remind_import(db, at("2028-05-30T00:00:00")));
	CHECK(books::should_remind_import(db, at("2028-05-31T00:00:00")));
	CHECK_STR(books::import_state(db).dump(), R"({"lastImportedOn":"2027-06-01","lastImportedCount":1,"lastReminderOn":"2026-12-20"})");
}

TEST(books_unannounced, "本: 見つけた新刊は、知らせるまで残り、同じ題名では増えない") {
	db::Database db = opened();
	const books::WatchTarget target{ books::WatchKind::author, "山田", 1, 5 };
	const std::optional<Json> first = books::record_release(db, target, book("本 1", "山田", "2026-12"), at("2026-12-20T12:00:00"));
	CHECK(first.has_value());
	CHECK(!books::record_release(db, target, book("本1!", "山田", "2027"), at("2026-12-20T12:00:00")));
	CHECK_EQ(books::unannounced_releases(db, 20).items().size(), 1u);
	books::mark_announced(db, { first->at("id").as_number() }, at("2026-12-20T12:10:00"));
	CHECK(books::unannounced_releases(db, 20).items().empty());
	CHECK_EQ(books::list_releases(db, 20).items().size(), 1u);
}

TEST(books_import_rollback, "本: 取り込みの途中で失敗したら、1 冊も入らない") {
	db::Database db = opened();
	db.exec("CREATE TRIGGER no_bad BEFORE INSERT ON books WHEN NEW.title = 'だめ' BEGIN SELECT RAISE(ABORT, 'no'); END;");
	CHECK_THROWS(books::import_records(db, books::read_records("Title\n本\nだめ", books::RecordFormat::csv), at("2027-06-01T12:00:00")));
	CHECK_EQ(testing_support::scalar_int(db, "SELECT COUNT(*) FROM books"), 0);
}

TEST(books_single_flight, "本: 動いている仕事と重なったら断るか、その結果を待つ") {
	books::SingleFlight flight;
	std::promise<void> started;
	std::promise<void> gate;
	std::atomic<int> runs = 0;
	auto first = std::async(std::launch::async, [&] {
		return flight.run_or_join([&] {
			++runs;
			started.set_value();
			gate.get_future().wait();
			return Json("一つ目");
		});
	});
	started.get_future().wait();
	const auto never = [&] {
		++runs;
		return Json("二つ目");
	};
	CHECK(!flight.run_if_idle(never));
	auto joined = std::async(std::launch::async, [&] { return flight.run_or_join(never); });
	CHECK(joined.wait_for(std::chrono::milliseconds(20)) == std::future_status::timeout);
	gate.set_value();
	CHECK_STR(first.get().as_string(), "一つ目");
	(void)joined.get();
	CHECK_THROWS(flight.run_if_idle([]() -> Json { throw std::runtime_error("失敗"); }));
	CHECK(flight.run_if_idle(never).has_value());
}
