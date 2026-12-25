// Domain: service-runtime
#include "chains/record_store.hpp"

#include <optional>
#include <string>
#include <utility>

#include <memoria/shared/path_text.hpp>
#include <portus/json.hpp>

namespace memoria::server::chains {

namespace {

lapilli::sqlite::Database open(const std::filesystem::path& data_dir) {
	std::filesystem::create_directories(data_dir);
	lapilli::sqlite::OpenOptions options;
	options.create = true;
	options.wal = true;
	lapilli::sqlite::Database database = lapilli::sqlite::Database::open(shared::utf8_from_path(data_dir / kRecordsFile), options);
	database.exec(R"sql(
		CREATE TABLE IF NOT EXISTS chain_records (
			service TEXT NOT NULL,
			chain TEXT NOT NULL,
			call TEXT NOT NULL,
			record TEXT NOT NULL,
			PRIMARY KEY (service, chain, call)
		) WITHOUT ROWID)sql");
	return database;
}

std::optional<portus::ChainRecord> read_record(const std::string& text) {
	try {
		return portus::parse_chain_record(portus::Json::parse(text)).value;
	} catch (const portus::JsonError&) {
		return std::nullopt;
	}
}

}

RecordStore::RecordStore(const std::filesystem::path& data_dir) : database_(open(data_dir)) {}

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
