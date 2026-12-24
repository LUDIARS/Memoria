// Domain: error-log
#include "error_log/store.hpp"

#include <string>

#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;

TEST(error_log_safe_path, "失敗の記録: クエリとトークンらしい文字列を残さない") {
	CHECK_STR(error_log::safe_path("/a?token=x#y"), "/a");
	CHECK_STR(error_log::safe_path("/t/" + std::string(40, 'k') + "/b"), "/t/:id/b");
	CHECK_STR(error_log::safe_path("/t/" + std::string(39, 'k')), "/t/" + std::string(39, 'k'));
	CHECK_EQ(error_log::safe_path("/" + std::string(600, '.')).size(), std::size_t{ 500 });
	//500 単位は UTF-16 で数える。絵文字は 2 単位で、半分に切らない
	CHECK_STR(error_log::safe_path("/" + std::string(498, '.') + "\U0001F600"), "/" + std::string(498, '.'));
}

TEST(error_log_bounded, "失敗の記録: 500 件だけ残し、新しい 200 件を返す") {
	db::Database memory = testing_support::memory_db();
	db::ensure_error_log_schema(memory);
	db::SharedDatabase shared(std::move(memory));
	error_log::Store store(shared);
	for (int i = 0; i < 510; ++i) store.record("GET", "/route/" + std::to_string(i), 500, "2026-01-01T00:00:00.000Z");
	const auto entries = store.list();
	CHECK_EQ(entries.size(), std::size_t{ 200 });
	CHECK_STR(entries.front().path, "/route/509");
	CHECK_EQ(shared.with([](db::Database& db) { return testing_support::scalar_int(db, "SELECT count(*) FROM app_http_errors"); }), 500);
}
