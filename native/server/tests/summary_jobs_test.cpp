// Domain: memo-and-diary
//要約の依頼文と結果の行は native/parity/cases/summary.mjs で Node 版と比べる。ここは、本文の取り出しと、途中で終わるときの扱い
#include "bookmarks/summary_jobs.hpp"

#include <atomic>
#include <filesystem>
#include <memory>
#include <thread>

#include <memoria/shared/path_text.hpp>

#include "bookmarks/summarize.hpp"
#include "llm/reply_json.hpp"
#include "memory_db.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

std::string reason(std::string_view reply) {
	try {
		return llm::parse_json(llm::json_part(reply)).dump();
	} catch (const std::exception& error) {
		return error.what();
	}
}

}

//期待値は Node 版の htmlToText の結果
TEST(page_text_shapes, "本文の取り出し: 見えない要素を除き、空白と空行を詰める") {
	CHECK_STR(bookmarks::page_text("<title>題 </title><style>x</style>\n\n\n\n<p>a\t \tb<br>c&nbsp;</p><svg><text>図</text></svg><SCRIPT>1</SCRIPT>d"), "題 \n\na b\nc\u00A0d");
	CHECK_STR(bookmarks::page_text("前<script>閉じない"), "前");
	CHECK_STR(bookmarks::page_text("a&am<script></script>p;b"), "a&b");
	CHECK_STR(bookmarks::page_text("<pre>\n\n\n x</pre>"), "x");
}

TEST(reply_json_parts, "返事の JSON: 前置きと囲みを外す。読めなければ理由を返す") {
	CHECK_STR(reason("はい。\n```json\n{\"a\": {\"b\": 1}}\n```"), R"({"a":{"b":1}})");
	CHECK_STR(reason(" [1] "), "[1]");
	CHECK_STR(reason("  "), "Unexpected end of JSON input");
	CHECK_STR(reason("null"), "null");
	CHECK(reason("} {").starts_with("invalid json"));
}

TEST(summary_interrupted, "要約: 本体が終わるときに途中だった分は、待ちのまま残り、次に積み直せる") {
	const testing::TempPath name;
	const std::filesystem::path dir = memoria::shared::path_from_utf8(name.str() + ".d");
	{
		const bookmarks::HtmlFiles files(dir);
		db::Database db = testing_support::memory_db();
		db::ensure_all_schemas(db);
		db.exec("INSERT INTO bookmarks (id, url, title, html_path, status) VALUES (1, 'https://a.test/', 'a', '" + files.save("<p>x</p>") + "', 'pending');"
			"INSERT INTO app_settings (key, value) VALUES ('llm.summarize.provider', 'gamma')");
		db::SharedDatabase database(std::move(db));
		llm::RunnerOptions options;
		options.config = [&] { return llm::load_config(database.with(settings::load), [](const char*) { return std::nullopt; }); };
		options.stop = std::make_shared<const std::atomic<bool>>(true);
		llm::Runner llm(std::move(options));
		jobs::FifoQueue queue{ portus::Logger{} };
		CHECK_EQ(bookmarks::enqueue_pending_summaries({ database, files, llm, queue }), std::size_t{ 1 });
		while (queue.status().depth > 0) std::this_thread::yield();
		CHECK_STR(database.with([](db::Database& opened) { return testing_support::scalar_text(opened, "SELECT status || ':' || COALESCE(error, '-') FROM bookmarks"); }), "pending:-");
	}
	std::error_code error;
	std::filesystem::remove_all(dir, error);
}
