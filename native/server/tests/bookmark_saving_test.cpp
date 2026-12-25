// Domain: memo-and-diary
#include "bookmarks/bulk_save.hpp"
#include "bookmarks/store.hpp"

#include <filesystem>
#include <iterator>
#include <stdexcept>

#include <memoria/shared/path_text.hpp>

#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using portus::Json;

namespace {

class TempDir {
public:
	TempDir() { std::filesystem::create_directories(path()); }
	~TempDir() {
		std::error_code error;
		std::filesystem::remove_all(path(), error);
	}
	TempDir(const TempDir&) = delete;
	TempDir& operator=(const TempDir&) = delete;

	[[nodiscard]] std::filesystem::path path() const { return memoria::shared::path_from_utf8(name_.str() + ".d"); }
	[[nodiscard]] std::ptrdiff_t file_count() const {
		return std::distance(std::filesystem::directory_iterator(path()), std::filesystem::directory_iterator());
	}

private:
	testing::TempPath name_;
};

db::Database full_db() {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	return db;
}

}

TEST(bulk_save_results, "まとめて保存: 1 件ずつの結果と、履歴からの題名") {
	const TempDir dir;
	const bookmarks::HtmlFiles files(dir.path());
	db::SharedDatabase database(full_db());
	database.with([](db::Database& db) {
		db.exec("INSERT INTO bookmarks (url, title, html_path) VALUES ('https://old.test/', '前から', 'x.html');"
			"INSERT INTO page_visits (url, title) VALUES ('https://old.test/', 'a'), ('https://visited.test/', '履歴の題名'), ('https://broken.test/', 'b')");
	});
	std::vector<std::int64_t> queued;
	const bookmarks::BulkSaveDeps deps{
		.database = database, .files = files,
		.summaries = { [&](std::int64_t id) { queued.push_back(id); }, [] { return std::size_t{ 0 }; } },
		.fetch_page = [](const std::string& url, const runtime::StopFlag&) -> bookmarks::FetchedPage {
			if (url == "https://broken.test/") throw std::runtime_error("HTTP 500 ");
			return { "<p>" + url + "</p>", url == "https://new.test/" ? "" : "取った題名" };
		},
	};
	const Json urls = Json::array({ "https://old.test/", "https://visited.test/", "https://new.test/", "https://broken.test/", "HTTP://x/", 5, "https://new.test/" });
	Json results = Json::array();
	for (const Json& url : urls.items()) results.push_back(bookmarks::save_url(deps, url, {}));
	CHECK_STR(results.dump(),
		R"([{"url":"https://old.test/","status":"duplicate","id":1},{"url":"https://visited.test/","status":"queued","id":2},)"
		R"({"url":"https://new.test/","status":"queued","id":3},{"url":"https://broken.test/","status":"error","error":"HTTP 500 "},)"
		R"({"url":"HTTP://x/","status":"skipped","error":"invalid url"},{"url":"5","status":"skipped","error":"invalid url"},)"
		R"({"url":"https://new.test/","status":"duplicate","id":3}])");
	CHECK_EQ(queued, (std::vector<std::int64_t>{ 2, 3 }));
	database.with([](db::Database& db) {
		CHECK_STR(testing_support::scalar_text(db, "SELECT group_concat(title, '|') FROM bookmarks"), "前から|履歴の題名|https://new.test/");
		CHECK_STR(testing_support::scalar_text(db, "SELECT group_concat(url, '|') FROM page_visits"), "https://broken.test/");
	});
	CHECK_EQ(dir.file_count(), 2);
}

TEST(bulk_save_without_summary, "まとめて保存: 保存したら要約する設定を切ってあれば、要約を頼まず、待ちの印も残さない") {
	const TempDir dir;
	const bookmarks::HtmlFiles files(dir.path());
	db::SharedDatabase database(full_db());
	database.with([](db::Database& db) { db.exec("INSERT INTO app_settings (key, value) VALUES ('features.bookmarks.auto_summarize', '0')"); });
	std::vector<std::int64_t> queued;
	const bookmarks::BulkSaveDeps deps{
		.database = database, .files = files,
		.summaries = { [&](std::int64_t id) { queued.push_back(id); }, [] { return std::size_t{ 0 }; } },
		.fetch_page = [](const std::string&, const runtime::StopFlag&) -> bookmarks::FetchedPage { return { "<p>x</p>", "題名" }; },
	};
	CHECK_STR(bookmarks::save_url(deps, "https://new.test/", {}).dump(), R"({"url":"https://new.test/","status":"queued","id":1})");
	CHECK(queued.empty());
	database.with([](db::Database& db) { CHECK_STR(testing_support::scalar_text(db, "SELECT status FROM bookmarks"), "done"); });
}

TEST(save_page_duplicate, "保存: 書いている間に同じ URL が入っていたら、書いたファイルを残さない") {
	const TempDir dir;
	const bookmarks::HtmlFiles files(dir.path());
	db::SharedDatabase database(full_db());
	const bookmarks::SavedPage first = save_page(database, files, "https://a.test/", std::string(600, 'x'), "<p>1</p>");
	const bookmarks::SavedPage second = save_page(database, files, "https://a.test/", "t", "<p>2</p>");
	CHECK(!first.duplicate && second.duplicate);
	CHECK_EQ(first.id, second.id);
	CHECK_EQ(first.title.size(), std::size_t{ 500 });
	CHECK_EQ(dir.file_count(), 1);
}

TEST(html_files_missing, "保存した HTML: 名前の無い行は、ファイルが無いものとして扱う") {
	const TempDir dir;
	const bookmarks::HtmlFiles files(dir.path());
	CHECK(!files.exists(""));
	CHECK(!files.read(""));
	files.remove("");
	const std::string name = files.save("本文");
	CHECK_STR(files.read(name).value_or("-"), "本文");
	files.remove(name);
	CHECK(!files.exists(name));
	CHECK(std::filesystem::exists(dir.path()));
}
