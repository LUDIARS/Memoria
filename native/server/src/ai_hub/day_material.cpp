// Domain: ai-hub
#include "ai_hub/day_material.hpp"

#include <cstddef>
#include <optional>
#include <utility>

#include <memoria/shared/file_text.hpp>
#include <memoria/shared/path_text.hpp>
#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "http/request.hpp"
#include "js/text.hpp"
#include "js/utf8.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

constexpr const char* kDefaultSessionLogDir = "E:/Document/Ars/session-logs";
constexpr std::size_t kMaxSessionLogBytes = 16 * 1024 * 1024;
constexpr std::size_t kMaxSessionLogUnits = 12'000;
constexpr std::size_t kMaxEventUnits = 300;

//"2026-01-02T03:04:05Z" の "03:04"。時刻が無ければ全体
std::string clock_of(const std::string& occurred_at) {
	constexpr std::size_t kClockStart = 11;
	constexpr std::size_t kClockLength = 5;
	return occurred_at.size() > kClockStart ? occurred_at.substr(kClockStart, kClockLength) : occurred_at;
}

std::string event_line(const Json& event) {
	const std::string& source = event.at("source").as_string();
	const std::string line = "- " + clock_of(event.at("occurred_at").as_string()) + " (" + event.at("kind").as_string() + ")" + (source.empty() ? "" : " [" + source + "]")
		+ " " + js::slice_units(js::collapse_whitespace(event.at("content").as_string()), kMaxEventUnits);
	return std::string(portus::ecma_trim(line));
}

//無い・読めない・空なら nullopt。補助の材料なので、無くても進む
std::optional<std::string> read_session_log(const EnvLookup& env, const std::string& date) {
	if (!http::looks_like_date(date)) return std::nullopt;		//ファイルの名前にするので、日付のほかは使わない
	const std::string dir = env("MEMORIA_SESSION_LOG_DIR").value_or("");
	const std::optional<std::string> bytes = shared::read_file(shared::path_from_utf8(dir.empty() ? kDefaultSessionLogDir : dir) / (date + ".md"), kMaxSessionLogBytes);
	if (!bytes) return std::nullopt;
	std::string text = portus::utf8_decode_lossy(*bytes, false);
	return portus::ecma_trim(text).empty() ? std::nullopt : std::optional(std::move(text));
}

}

DayMaterial day_material(db::SharedDatabase& database, const EnvLookup& env, const std::string& date) {
	const Json events = database.with([&](db::Database& db) {
		return db::select_all(db, "SELECT kind, occurred_at, source, content FROM activity_events WHERE date(occurred_at, 'localtime') = ? ORDER BY occurred_at ASC", { date });
	});
	std::string out = "# " + date + " の作業ログ\n\n## 活動イベント (activity_events, " + std::to_string(events.items().size()) + " 件)";
	for (const Json& event : events.items()) out += "\n" + event_line(event);
	if (events.items().empty()) out += "\n(イベントなし)";
	const std::optional<std::string> log = read_session_log(env, date);
	if (log) out += "\n\n## セッションログ (補助)\n" + js::slice_units(*log, kMaxSessionLogUnits);
	return { .text = std::move(out), .events = events.items().size(), .has_session_log = log.has_value() };
}

}
