// Domain: feed-ingestion
//ページの読み方は native/parity/cases/rail-status.mjs で Node 版と比べる。ここは、取り直しと古さの印
#include "rail_status/board.hpp"

#include <stdexcept>

#include "test.hpp"

using namespace memoria::server;
using rail_status::KantoPage;

namespace {

KantoPage page_of(int lines) {
	KantoPage page{ .updated_at = "9月24日 13時24分更新", .lines = {} };
	for (int id = 0; id < lines; ++id) page.lines.push_back({ "/diainfo/" + std::to_string(id) + "/0", "路線", "事業者", id == 0 ? "遅延" : "平常運転", "案内" });
	return page;
}

}

TEST(rail_board, "運行情報: 取れない・欠けたときは前の控えを残し、10 分で古いとする") {
	std::int64_t now = 0;
	KantoPage page = page_of(100);
	bool fails = false;
	rail_status::Board board([&] { if (fails) throw std::runtime_error("x"); return page; }, portus::Logger(), [&] { return now; });
	const auto summary = [&] {
		const portus::Json state = board.state();
		return state.at("status").as_string() + " " + state.at("fetchedAt").dump() + " " + state.at("stale").dump() + " " + state.at("error").dump() + " " + std::to_string(state.at("lines").items().size());
	};
	CHECK_STR(summary(), "pending null true null 0");
	board.refresh();
	CHECK_STR(summary(), R"(ok "1970-01-01T00:00:00.000Z" false null 100)");
	now = 599'999;
	CHECK_STR(summary(), R"(ok "1970-01-01T00:00:00.000Z" false null 100)");
	now = 600'000;
	CHECK_STR(summary(), R"(ok "1970-01-01T00:00:00.000Z" true null 100)");
	fails = true;
	board.refresh();
	CHECK_STR(summary(), R"(error "1970-01-01T00:00:00.000Z" true "source_fetch_failed" 100)");
	fails = false;
	page = page_of(89);
	board.refresh();
	CHECK_STR(summary(), R"(error "1970-01-01T00:00:00.000Z" true "source_fetch_failed" 100)");
	page = page_of(90);
	board.refresh();
	CHECK_STR(summary(), R"(ok "1970-01-01T00:10:00.000Z" false null 90)");
}
