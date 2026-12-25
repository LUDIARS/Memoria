// Domain: service-runtime
#pragma once
//再起動の後も残すチェーンの記録 (<data_dir>/chains.db)。Node 版と分け合う memoria.db には置かない
#include <filesystem>
#include <vector>

#include <lapilli/sqlite.hpp>
#include <portus/chain_host.hpp>

namespace memoria::server::chains {

inline constexpr const char* kRecordsFile = "chains.db";

//Thread-safety: not thread-safe。台帳の糸だけが使う。失敗は lapilli::sqlite::Error
class RecordStore {
public:
	//無ければ作る
	explicit RecordStore(const std::filesystem::path& data_dir);

	void save(const portus::ChainRecord& record);
	void forget(const portus::ChainKey& key);
	//読めない行は飛ばして消す
	[[nodiscard]] std::vector<portus::ChainRecord> load_all();

private:
	lapilli::sqlite::Database database_;
};

}
