// Domain: service-runtime
#pragma once
//再起動の後も残すチェーンの記録 (<data_dir>/chains.db)。Node 版と分け合う memoria.db には置かない
#include <chrono>
#include <filesystem>
#include <vector>

#include <lapilli/sqlite.hpp>
#include <portus/chain_host.hpp>

namespace memoria::server::chains {

inline constexpr const char* kRecordsFile = "chains.db";
//前の本体が終わるのを待つ長さ。止める合図を受けた本体の後始末 (main.cpp の kDrainTimeoutMs) が収まる長さにする
inline constexpr std::chrono::milliseconds kOwnerPatience{ 10'000 };

//記録は、一つの本体だけが持つ。開いてから破棄するまで、ほかのプロセスはこのファイルを読むことも書くこともできない。落ちれば OS が外す
//Thread-safety: not thread-safe。台帳の糸だけが使う。失敗は lapilli::sqlite::Error
class RecordStore {
public:
	//無ければ作る。ほかの本体が持っていれば patience まで待ち、それでも空かなければ std::runtime_error
	explicit RecordStore(const std::filesystem::path& data_dir, std::chrono::milliseconds patience = kOwnerPatience);

	void save(const portus::ChainRecord& record);
	void forget(const portus::ChainKey& key);
	//読めない行は飛ばして消す
	[[nodiscard]] std::vector<portus::ChainRecord> load_all();

private:
	lapilli::sqlite::Database database_;
};

}
