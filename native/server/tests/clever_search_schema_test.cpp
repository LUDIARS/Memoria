// Domain: clever-search
#include "db/schema/schema.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;
using testing_support::memory_db;
using testing_support::scalar_int;
using testing_support::scalar_text;

namespace {

constexpr const char* kInsertBookmark =
	"INSERT INTO bookmarks (id, url, title, html_path, summary) VALUES (1, 'https://example.com/a', '量子の本', 'a.html', 'もつれの話')";

const std::string kBookmarkContent = "SELECT content FROM clever_search_sources WHERE source_type = 'bookmark' AND source_id = '1'";

}

TEST(clever_follows_rows, "横断検索: 行の追加・更新・削除が写しと全文検索に映る") {
	db::Database db = memory_db();
	db::ensure_all_schemas(db);
	db.exec(kInsertBookmark);
	CHECK_STR(scalar_text(db, kBookmarkContent), "https://example.com/a\nもつれの話\n\n");
	CHECK_EQ(scalar_int(db, "SELECT count(*) FROM clever_search_fts WHERE clever_search_fts MATCH '\"もつれ\"'"), 1);
	db.exec("UPDATE bookmarks SET memo = '読みかけ' WHERE id = 1");
	CHECK_STR(scalar_text(db, kBookmarkContent), "https://example.com/a\nもつれの話\n読みかけ\n");
	db.exec("DELETE FROM bookmarks WHERE id = 1");
	CHECK_EQ(scalar_int(db, "SELECT count(*) FROM clever_search_sources"), 0);
	CHECK_EQ(scalar_int(db, "SELECT count(*) FROM clever_search_fts WHERE clever_search_fts MATCH '\"もつれ\"'"), 0);
}

TEST(clever_follows_categories, "横断検索: しおりの分類の変更が写しに映る") {
	db::Database db = memory_db();
	db::ensure_all_schemas(db);
	db.exec(kInsertBookmark);
	db.exec("INSERT INTO bookmark_categories (bookmark_id, category) VALUES (1, '物理')");
	CHECK_STR(scalar_text(db, kBookmarkContent), "https://example.com/a\nもつれの話\n\n物理");
	db.exec("DELETE FROM bookmark_categories");
	CHECK_STR(scalar_text(db, kBookmarkContent), "https://example.com/a\nもつれの話\n\n");
}

TEST(clever_seeds_once, "横断検索: 写しが空のときだけ、すでにある行から作る") {
	db::Database db = memory_db();
	db::ensure_bookmarks_schema(db);
	db.exec(kInsertBookmark);
	db::ensure_all_schemas(db);
	CHECK_EQ(scalar_int(db, "SELECT count(*) FROM clever_search_sources"), 1);
	db.exec("UPDATE clever_search_sources SET title = '手で変えた'");
	db::ensure_all_schemas(db);
	CHECK_STR(scalar_text(db, "SELECT title FROM clever_search_sources"), "手で変えた");
}

TEST(clever_renamed_key, "横断検索: 主キーが変わると前の写しは残らない") {
	db::Database db = memory_db();
	db::ensure_all_schemas(db);
	db.exec(kInsertBookmark);
	db.exec("UPDATE bookmarks SET id = 7 WHERE id = 1");
	CHECK_STR(scalar_text(db, "SELECT group_concat(source_id) FROM clever_search_sources"), "7");
}
