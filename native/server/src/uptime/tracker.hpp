// Domain: service-runtime
#pragma once
//本体がいつ動いていたかの記録 (server/local/uptime.ts)。1 秒ごとに heartbeat.json へ今の時刻を書き、
//次の起動でその時刻との差を見て、強制終了でも止まっていた間が分かるようにする
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <string_view>

#include <portus/json.hpp>
#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::uptime {

//これより長く途切れたら、再起動ではなく停止とみなす
inline constexpr int kDowntimeThresholdMs = 5 * 60'000;

//Thread-safety: thread-safe。書き込みは中のスレッドで 1 秒ごとに動く
class Tracker {
public:
	//起動と、前の回との途切れを記録して、書き始める
	Tracker(db::SharedDatabase& database, const std::filesystem::path& data_dir, portus::Logger log);
	Tracker(const Tracker&) = delete;
	Tracker& operator=(const Tracker&) = delete;

	//合図を受けて終わることを記録し、書くのをやめる。signal は "SIGTERM" など。2 回目からは何もしない。
	//呼ばずに破棄すると、次の起動では強制終了と同じ扱いになる
	void record_stop(std::string_view signal);

	//いまの heartbeat.json の中身。読めなければ null
	[[nodiscard]] portus::Json heartbeat() const;

private:
	void record_start(std::int64_t started_ms);
	void beat();

	db::SharedDatabase& database_;
	const std::filesystem::path file_;
	const portus::Logger log_;
	const std::string started_at_;
	mutable std::mutex file_mutex_;			//書きかけを読まないように
	bool has_stopped_ = false;				//file_mutex_ で守る
	runtime::PeriodicTask ticks_;
};

}
