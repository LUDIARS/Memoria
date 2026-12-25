// Domain: public-web-access
//ページ情報とドメインの辞書が使う取り方。Node 版との見比べは native/parity/llm.mjs と cases/domains.mjs
#include "net/browser_page.hpp"

#include <atomic>
#include <memory>

#include "canned_server.hpp"
#include "db/shared_database.hpp"
#include "domains/domain_jobs.hpp"
#include "memory_db.hpp"
#include "net/public_fetch.hpp"
#include "page_metadata/describe_page.hpp"
#include "runtime/stop.hpp"
#include "runtime/temp_dir.hpp"
#include "test.hpp"

using namespace memoria::server;
using testing_support::CannedServer;

namespace {

constexpr std::chrono::seconds kPatience{ 10 };

//どの名前も 8.8.8.8 と答え、つなぐ先だけを手元の相手に読み替える
net::PublicNetwork network_to(const CannedServer& server) {
	net::PublicNetwork network;
	network.lookup = [](const std::string&) { return std::vector{ *net::parse_ip_address("8.8.8.8") }; };
	network.connect = [port = server.port()](const net::IpAddress&, int, const net::Patience& patience) {
		return net::connect_to(*net::parse_ip_address("127.0.0.1"), port, patience);
	};
	return network;
}

std::string response(const std::string& head, const std::string& body) {
	return "HTTP/1.1 " + head + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

llm::RunnerOptions unused_llm() {
	llm::RunnerOptions options;
	options.config = [] { return llm::Config{}; };
	return options;
}

net::CancelFlag stopped_flag() {
	return std::make_shared<const std::atomic<bool>>(true);
}

}

TEST(browser_page_reads, "ページを取る: 文字コードと見出しを UTF-8 に直し、HTML でなければ本文を読まない") {
	CannedServer server({
		response("200 OK\r\nContent-Type: text/html; charset=shift_jis\r\nServer: caf\xE9\r\nServer: b", "<title>\x93\xFA\x96\x7B</title>"),
		response("200 OK\r\nContent-Type: text/html; charset=gbk", "<title>abc</title>"),
		"HTTP/1.1 200 OK\r\nContent-Type: video/mp4\r\nContent-Length: 999999999\r\n\r\nx",
		response("403 Forbidden\r\nContent-Type: text/html", "<title>x</title>"),
	});
	const net::PublicNetwork network = network_to(server);
	const net::BrowserPage page = net::fetch_browser_page("http://a.test/", kPatience, {}, network);
	CHECK(page.is_ok() && page.is_html);
	CHECK_STR(page.html, "<title>日本</title>");
	CHECK_STR(page.header("server"), "café, b");
	CHECK_STR(page.header("none"), "");
	CHECK_STR(net::fetch_browser_page("http://a.test/", kPatience, {}, network).html, "<title>abc</title>");
	const net::BrowserPage video = net::fetch_browser_page("http://a.test/", kPatience, {}, network);
	CHECK(video.is_ok() && !video.is_html && video.html.empty());
	const net::BrowserPage refused = net::fetch_browser_page("http://a.test/", kPatience, {}, network);
	CHECK_EQ(refused.status, 403);
	CHECK(refused.html.empty());
}

TEST(browser_page_cut, "ページを取る: 大きすぎる本文は、長さの書き方によらず頭だけを使う") {
	net::PublicFetchOptions options;
	options.max_bytes = 3;
	options.is_cut = true;
	for (const char* text : { "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\n12345", "HTTP/1.1 200 OK\r\n\r\n12345", "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n2\r\n12\r\n3\r\n345\r\n0\r\n\r\n" }) {
		CannedServer server({ text });
		CHECK_STR(net::fetch_public("http://a.test/", options, network_to(server)).body, "123");
	}
}

TEST(browser_page_stops, "ページを取る: 本体が終わるための打ち切りは、失敗と区別する") {
	CannedServer silent({ "" });
	bool is_stopped = false;
	try {
		(void)net::fetch_browser_page("http://a.test/", kPatience, stopped_flag(), network_to(silent));
	} catch (const runtime::Stopped&) {
		is_stopped = true;
	}
	CHECK(is_stopped);
}

TEST(describe_page_private, "ページ情報: 転送先が公開でないアドレスなら、取りに行かずに行を消す") {
	CannedServer server({ response("302 Found\r\nLocation: http://169.254.169.254/latest/", "") });
	llm::Runner llm(unused_llm());
	const page_metadata::Description found = page_metadata::describe_page("http://a.test/", llm, {}, network_to(server));
	CHECK(found.is_gone);
	CHECK_STR(found.patch.error.value_or(""), "fetch: URL resolves to a non-public address");
}

TEST(new_domain_skips, "ドメインの辞書: http(s) でない URL と、この端末のページは積まない") {
	db::Database db = testing_support::memory_db();
	db::ensure_all_schemas(db);
	db::SharedDatabase database(std::move(db));
	llm::Runner llm(unused_llm());
	const runtime::TempDir dir("memoria-domains");
	chains::Ledger ledger(dir.path(), portus::Logger{});
	jobs::FifoQueue queue{ portus::Logger{} };
	for (const char* url : { "chrome-extension://abc/x.html", "about:blank", "http://LOCALHOST:1/", "http://127.1/", "https://[::1]/", "x" }) {
		domains::enqueue_new_domain({ database, llm, queue, ledger }, url);
	}
	CHECK_EQ(database.with([](db::Database& opened) { return testing_support::scalar_int(opened, "SELECT COUNT(*) FROM domain_catalog"); }), 0);
	CHECK_EQ(queue.status().depth, std::size_t{ 0 });
}
