// Domain: feed-ingestion
#include "rail_status/board.hpp"

#include <chrono>
#include <exception>
#include <stdexcept>
#include <string_view>
#include <utility>

#include <portus/text.hpp>

#include "js/date_parse.hpp"
#include "net/known_service.hpp"

namespace memoria::server::rail_status {

using portus::Json;

namespace {

constexpr std::chrono::milliseconds kInterval = std::chrono::minutes(5);
constexpr int kTimeoutMs = 15'000;
constexpr std::size_t kMaxPageBytes = 2 * 1024 * 1024;
constexpr double kMinKeptShare = 0.9;		//前より 1 割を超えて路線が減ったら、ページが欠けたとみなす

}

LoadPage kanto_page_loader(EnvLookup env, runtime::StopFlag stop) {
	return [env = std::move(env), stop = std::move(stop)] {
		const portus::FetchResponse response = net::call_service({
			.url = net::service_base(env, "MEMORIA_YAHOO_TRANSIT_BASE", kSourceSite) + kSourcePath,
			.headers = { { "User-Agent", "Memoria-RailStatus/1.0" }, { "Accept", "text/html" } }, .body = {},
			.timeout_ms = kTimeoutMs, .max_answer_bytes = kMaxPageBytes,
		}, stop);
		if (!response.ok() || !response.headers.get("content-type").contains("text/html")) {
			throw std::runtime_error("the page is unavailable (status " + std::to_string(response.status) + ")");
		}
		return parse_kanto_page(portus::utf8_decode_lossy(response.body));
	};
}

Board::Board(LoadPage load, portus::Logger log, Clock now_ms)
	: load_(std::move(load)), log_(std::move(log)), now_ms_(std::move(now_ms)), task_("rail status", [this] { refresh(); }, log_) {}

void Board::start() {
	task_.schedule({ .interval = kInterval });
}

void Board::refresh() {
	try {
		replace(load_());
	} catch (const std::exception& error) {
		log_.warn(std::string("[rail-status] refresh failed: ") + error.what());
		const std::lock_guard lock(mutex_);
		status_ = "error";
	}
}

void Board::replace(KantoPage page) {
	const std::lock_guard lock(mutex_);
	if (static_cast<double>(page.lines.size()) < static_cast<double>(page_.lines.size()) * kMinKeptShare) throw std::runtime_error("unexpected_line_loss");
	page_ = std::move(page);
	status_ = "ok";
	fetched_at_ = now_ms_();
}

Json Board::state() const {
	const std::lock_guard lock(mutex_);
	const bool is_ok = std::string_view(status_) == "ok";
	Json lines = Json::array();
	for (const Line& line : page_.lines) lines.push_back(to_json(line));
	return Json::object({
		{ "version", 1 }, { "source", "yahoo-kanto" }, { "sourceUrl", std::string(kSourceSite) + kSourcePath }, { "status", status_ },
		{ "fetchedAt", fetched_at_ ? Json(js::iso_string(static_cast<double>(*fetched_at_))) : Json() },
		{ "sourceUpdatedAt", fetched_at_ ? Json(page_.updated_at) : Json() },
		{ "stale", !is_ok || now_ms_() - *fetched_at_ >= kInterval.count() * 2 },
		{ "error", std::string_view(status_) == "error" ? Json("source_fetch_failed") : Json() }, { "lines", std::move(lines) },
	});
}

}
