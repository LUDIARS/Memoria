// Domain: feed-ingestion
//ディグの依頼文・返事・行は native/parity/cases/dig.mjs で Node 版と比べる。ここは、小さな部品の境目と、途中で終わるときの扱い
#include "dig/dig_jobs.hpp"

#include <atomic>
#include <memory>

#include "canned_server.hpp"
#include "dig/store.hpp"
#include "dig/theme.hpp"
#include "html/document.hpp"
#include "js/lower_case.hpp"
#include "memory_db.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;

namespace {

std::string theme_of(std::string_view query) {
	return dig::derive_theme(query).value_or("(なし)");
}

}

//期待値は Node 版の deriveDigTheme の結果
TEST(dig_theme_shapes, "ディグのテーマ: URL・2 文目・頼み言葉を除く") {
	CHECK_STR(theme_of("Rust の非同期ランタイムについて教えて。詳しく"), "Rust の非同期ランタイム");
	CHECK_STR(theme_of("https://a.test/x を調べて"), "を");
	CHECK_STR(theme_of("http:// だけ"), "http:// だけ");
	CHECK_STR(theme_of("  WebGPU\u3000 とは？ 続き"), "WebGPU");
	CHECK_STR(theme_of("Vulkanに関してしてほしい"), "Vulkan");
	CHECK_STR(theme_of("について教えて"), "(なし)");
	CHECK_STR(theme_of(" \n "), "(なし)");
}

//期待値は toLowerCase() の結果
TEST(lower_case_all_scripts, "小文字にする: 全角・記号つき・ギリシャ・4 バイトの文字") {
	CHECK_STR(js::to_lower_case("ABCＡＢＣ Ä Ÿ Σ Ж Ⅳ Ω K ǅ 𐐀 あ ß"), "abcａｂｃ ä ÿ σ ж ⅳ ω k ǆ 𐐨 あ ß");
	CHECK_STR(js::to_lower_case("İ"), "i\u0307");
}

TEST(html_element_relations, "HTML: クラス名と、外側の要素") {
	const html::Document page = html::Document::parse("<div class=' a\tb '><p><i>x</i></p></div><i class=ab>y</i>");
	const auto inner = page.find_element([&](html::Document::NodeId id) { return page.is_named(id, "i"); });
	CHECK(page.is_inside(inner, [&](html::Document::NodeId id) { return page.has_class(id, "b"); }));
	CHECK(!page.is_inside(inner, [&](html::Document::NodeId id) { return page.has_class(id, "ab"); }));
	CHECK(page.is_named(page.parent_of(inner), "p"));
	CHECK_EQ(page.find_all([&](html::Document::NodeId id) { return page.is_named(id, "i"); }).size(), std::size_t{ 2 });
}

TEST(dig_interrupted, "ディグ: 本体が終わるときに途中だった分は、失敗にせず待ちのまま残す") {
	testing_support::CannedServer silent({ "", "" });		//返事をしない LLM
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	db.exec("INSERT INTO app_settings (key, value) VALUES ('llm.dig.provider', 'gamma'), ('llm.dig_preview.provider', 'gamma'), ('llm.gamma.base_url', 'http://127.0.0.1:" + std::to_string(silent.port()) + "/v1')");
	db::SharedDatabase database(std::move(db));
	const auto stop = std::make_shared<std::atomic<bool>>(false);
	llm::RunnerOptions options;
	options.config = [&] { return llm::load_config(database.with(settings::load), [](const char*) { return std::nullopt; }); };
	options.stop = stop;
	llm::Runner llm(std::move(options));
	const runtime::TempDir dir("memoria-dig-test");
	chains::Ledger ledger(dir.path(), portus::Logger{});
	ledger.start();
	jobs::FifoQueue queue{ portus::Logger{} };
	//検索ページは、取りに行かない番地にしておく
	const dig::DigDeps deps{ database, llm, ledger, queue, { "http://127.0.0.1:9", "http://127.0.0.1:9" }, [](const push::Notice&) {} };
	const auto id = static_cast<double>(database.with([](db::Database& own) { return dig::insert(own, "調べる", "テーマ", std::nullopt); }));
	dig::start_dig(deps, { id, "調べる", "default", "テーマ" }, ledger.open(dig::kDigLane, ""));
	while (silent.requests().size() < 2) std::this_thread::sleep_for(std::chrono::milliseconds(1));
	*stop = true;
	ledger.request_stop();
	queue.request_stop();
	queue.join();
	ledger.join();
	CHECK_STR(database.with([](db::Database& own) { return testing_support::scalar_text(own, "SELECT status || COALESCE(error, '-') || COALESCE(preview_json, '-') FROM dig_sessions"); }), "pending--");
}
