// Domain: books
#include "books/import.hpp"

#include <algorithm>
#include <string>

#include "books/candidate.hpp"
#include "books/shelf.hpp"
#include "db/json_row.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"

namespace memoria::server::books {

using portus::Json;

namespace {

constexpr const char* kStateKey = "books.import_state";

Json stored_state(db::Database& db) {
	const Json row = db::select_one(db, "SELECT value FROM app_settings WHERE key = ?", { kStateKey });
	try {
		return Json::parse(row.at("value").as_string());
	} catch (const portus::JsonError&) {
		return {};		//まだ無いか、壊れている
	}
}

void save_state(db::Database& db, const Json& state) {
	db::execute(db, "INSERT INTO app_settings (key, value) VALUES (?, ?) ON CONFLICT(key) DO UPDATE SET value = excluded.value", { kStateKey, state.dump() });
}

//もうある本に足すもの。無ければ空
Json missing_parts(const Book& book, const ReadingRecord& record) {
	Json patch = Json::object();
	if (record.read_on && (!book.read_on || *record.read_on < *book.read_on)) patch.set("readOn", *record.read_on);		//初めて読んだ日を残す
	if (record.asin && !book.asin) patch.set("asin", *record.asin);
	return patch;
}

}

Json import_state(db::Database& db) {
	const Json stored = stored_state(db);
	const auto date = [&](const char* key) { return stored.at(key).is_string() ? stored.at(key) : Json(); };
	return Json::object({ { "lastImportedOn", date("lastImportedOn") }, { "lastImportedCount", stored.at("lastImportedCount").as_number() }, { "lastReminderOn", date("lastReminderOn") } });
}

Json import_records(db::Database& db, const std::vector<ReadingRecord>& records, std::int64_t now_ms) {
	int inserted = 0;
	int updated = 0;
	int skipped = 0;
	lapilli::sqlite::Transaction transaction(db);
	for (const ReadingRecord& record : records) {
		const std::optional<Book> book = find_same(db, record.isbn13, record.title);
		if (!book) {
			(void)insert(db, Json::object({ { "isbn13", json_or_null(record.isbn13) }, { "asin", json_or_null(record.asin) }, { "title", record.title }, { "authors", json_list(record.authors) },
				{ "readOn", json_or_null(record.read_on) }, { "source", "import" } }), now_ms);
			++inserted;
			continue;
		}
		const Json patch = missing_parts(*book, record);
		if (patch.members().empty()) {
			++skipped;
			continue;
		}
		(void)update(db, book->id, patch, now_ms);
		++updated;
	}
	transaction.commit();
	Json state = import_state(db);
	state.set("lastImportedOn", js::local_date(now_ms));
	state.set("lastImportedCount", inserted + updated);
	save_state(db, state);
	return Json::object({ { "parsed", records.size() }, { "inserted", inserted }, { "updated", updated }, { "skipped", skipped } });
}

bool should_remind_import(db::Database& db, std::int64_t now_ms) {
	constexpr std::int64_t kIntervalMs = std::int64_t{ 365 } * 86'400'000;
	const Json state = import_state(db);
	const std::string& reminded_on = state.at("lastReminderOn").as_string();
	if (reminded_on == js::local_date(now_ms)) return false;
	const std::string since = std::max(state.at("lastImportedOn").as_string(), reminded_on);
	if (since.empty()) return true;		//まだ 1 度も取り込んでいない
	const std::optional<std::int64_t> since_ms = js::parse_date(since + "T00:00:00");
	return since_ms && now_ms - *since_ms >= kIntervalMs;
}

void mark_import_reminded(db::Database& db, std::int64_t now_ms) {
	Json state = import_state(db);
	state.set("lastReminderOn", js::local_date(now_ms));
	save_state(db, state);
}

}
