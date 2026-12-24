// Domain: ai-hub
#pragma once
//毎日、設定した時刻 (既定は 6 時) に、昨日の記事と今日の助言を作る (server/ai-hub/scheduler.ts)
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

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

class Schedule {
public:
	explicit Schedule(ScheduleDeps deps);

	void start();
	void stop();

private:
	//始めるなら、2 度始めないように今日の印を先に付けて true
	[[nodiscard]] bool claim(std::string_view name, std::int64_t now_ms);

	ScheduleDeps deps_;
	//片方が長くかかっても、もう片方の時刻を逃さないように分ける
	runtime::PeriodicTask digest_;		//この 2 つは最後に置く (動いている回が上のものを使う)
	runtime::PeriodicTask advice_;
};

}
