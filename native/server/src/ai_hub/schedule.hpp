// Domain: ai-hub
#pragma once
//毎日、設定した時刻 (既定は 6 時) に、昨日の記事と今日の助言を作る (server/ai-hub/scheduler.ts)
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "runtime/periodic_task.hpp"
#include "settings/store.hpp"

namespace memoria::server::ai_hub {

//name ("ai_digest" か "ai_advice") の仕事を、この時刻に始めるか。切ってある・時刻が違う・今日はもう始めたなら false
[[nodiscard]] bool is_due(const settings::Values& settings, std::string_view name, std::int64_t now_ms);

struct ScheduleDeps {
	db::SharedDatabase& database;
	std::function<void(const std::string& date)> make_digest;
	std::function<void(const std::string& date)> make_advice;
	portus::Logger log;
};

//1 日 1 度の仕事を 1 つ。失敗したら、間を空けて、同じ回をやり直す
class DailyMaking {
public:
	using Make = std::function<void(std::int64_t started_ms)>;

	DailyMaking(db::SharedDatabase& database, std::string name, Make make) : database_(database), name_(std::move(name)), make_(std::move(make)) {}

	//1 分ごとに呼ぶ。make の例外はそのまま外へ出る
	void run_at(std::int64_t now_ms);

private:
	struct Attempt {
		std::int64_t started_ms = 0;		//決めた時刻に始めたときの時刻。やり直しでも同じものを渡す
		std::int64_t next_ms = 0;
		int left = 0;
	};

	//始めるなら、2 度始めないように今日の印を先に付けて true
	[[nodiscard]] bool claim(std::int64_t now_ms);

	db::SharedDatabase& database_;
	std::string name_;
	Make make_;
	std::optional<Attempt> attempt_;
};

class Schedule {
public:
	explicit Schedule(ScheduleDeps deps);

	void start();
	void stop();

private:
	DailyMaking digest_making_;
	DailyMaking advice_making_;
	//片方が長くかかっても、もう片方の時刻を逃さないように分ける
	runtime::PeriodicTask digest_;		//この 2 つは最後に置く (動いている回が上のものを使う)
	runtime::PeriodicTask advice_;
};

}
