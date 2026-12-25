// Domain: service-runtime
#include "chains/record_store.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include <memoria/shared/path_text.hpp>
#include <portus/json.hpp>

namespace memoria::server::chains {

namespace {

constexpr std::chrono::milliseconds kRetryEvery{ 100 };

//WAL より先に EXCLUSIVE にすると、最初に触ったときに取った鍵を、閉じるまで放さない (SQLite の locking_mode)
void take_ownership(lapilli::sqlite::Database& database) {
	database.exec("PRAGMA locking_mode = EXCLUSIVE");
	const std::optional<std::string> mode = database.prepare("PRAGMA journal_mode = WAL").first([](const auto& row) { return row.column_text(0); });
	if (mode != "wal") throw std::runtime_error("cannot use WAL for the chain records (journal_mode is " + mode.value_or("unknown") + ")");
	database.exec(R"sql(
		CREATE TABLE IF NOT EXISTS chain_records (
			service TEXT NOT NULL,
			chain TEXT NOT NULL,
			call TEXT NOT NULL,
			record TEXT NOT NULL,
			PRIMARY KEY (service, chain, call)
		) WITHOUT ROWID)sql");
}

//ほかの本体が持っていれば nullopt
std::optional<lapilli::sqlite::Database> try_open(const std::string& path) {
	lapilli::sqlite::OpenOptions options;
	options.create = true;
	options.busy_timeout_ms = 0;		//待つのは open がまとめて行う。鍵を取り合う途中の失敗は、開き直さないと進まない
	try {
		lapilli::sqlite::Database database = lapilli::sqlite::Database::open(path, options);
		take_ownership(database);
		return database;
	} catch (const lapilli::sqlite::Error& error) {
		if (error.code() != lapilli::sqlite::code::busy) throw;
		return std::nullopt;
	}
}

lapilli::sqlite::Database open(const std::filesystem::path& data_dir, std::chrono::milliseconds patience) {
	std::filesystem::create_directories(data_dir);
	const std::string path = shared::utf8_from_path(data_dir / kRecordsFile);
	const auto give_up = std::chrono::steady_clock::now() + patience;
	while (true) {
		if (std::optional<lapilli::sqlite::Database> database = try_open(path)) return std::move(*database);
		if (std::chrono::steady_clock::now() >= give_up) throw std::runtime_error("another Memoria is running with the same data folder (" + path + " is in use)");
		std::this_thread::sleep_for(kRetryEvery);
	}
}

std::optional<portus::ChainRecord> read_record(const std::string& text) {
	try {
		return portus::parse_chain_record(portus::Json::parse(text)).value;
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
}

}

RecordStore::RecordStore(const std::filesystem::path& data_dir, std::chrono::milliseconds patience) : database_(open(data_dir, patience)) {}

void RecordStore::save(const portus::ChainRecord& record) {
	database_.prepare("INSERT OR REPLACE INTO chain_records (service, chain, call, record) VALUES (?, ?, ?, ?)")
		.bind_all(record.key.service, record.key.chain, record.key.call, portus::to_json(record).dump())
		.run();
}

void RecordStore::forget(const portus::ChainKey& key) {
	database_.prepare("DELETE FROM chain_records WHERE service = ? AND chain = ? AND call = ?").bind_all(key.service, key.chain, key.call).run();
}

std::vector<portus::ChainRecord> RecordStore::load_all() {
	std::vector<portus::ChainRecord> records;
	std::vector<portus::ChainKey> unreadable;
	database_.prepare("SELECT service, chain, call, record FROM chain_records").for_each([&](const auto& row) {
		std::optional<portus::ChainRecord> record = read_record(row.column_text(3));
		if (record) records.push_back(std::move(*record));
		else unreadable.push_back({ row.column_text(0), row.column_text(1), row.column_text(2) });
	});
	for (const portus::ChainKey& key : unreadable) forget(key);
	return records;
}

}
