// Domain: environment-sensing
#pragma once
//朝の雨のまとめ: 設定した時刻 (既定は 7 時) ちょうどに 1 日 1 回、行きそうな場所の予報を突き合わせ、雨なら知らせる
#include <cstdint>

#include <portus/log.hpp>

#include "db/shared_database.hpp"
#include "push/notice.hpp"
#include "runtime/periodic_task.hpp"
#include "settings/store.hpp"
#include "weather/briefing_maker.hpp"

namespace memoria::server::weather {

//今の 1 分の間に作るものか
[[nodiscard]] bool is_briefing_due(const settings::Values& values, std::int64_t now_ms);

class MorningBriefing {
public:
	MorningBriefing(db::SharedDatabase& database, BriefingMaker& maker, push::Notify notify, portus::Logger log);

	void start();
	void stop() { task_.stop(); }

private:
	void run();

	db::SharedDatabase& database_;
	BriefingMaker& maker_;
	push::Notify notify_;
	portus::Logger log_;
	runtime::PeriodicTask task_;		//上のものを使うので最後に置く
};

}
