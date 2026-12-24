// Domain: home-presence-notice
#pragma once
//毎分、いまの位置と自宅を見比べて、帰宅と出発を知らせる (server/home-presence/evaluate.ts・scheduler.ts)
#include <cstdint>
#include <optional>

#include "db/schema/schema.hpp"
#include "home_presence/notice.hpp"
#include "runtime/periodic_task.hpp"

namespace memoria::server::home_presence {

//1 回分の判定。居場所の状態を保存し、出来事があれば返す。
//切ってある・自宅が無い・位置が無いか古いときは、状態も変えない (止まった端末の古い位置で間違えないため)
[[nodiscard]] std::optional<Event> evaluate(db::Database& db, std::int64_t now_ms);

class Watcher {
public:
	explicit Watcher(NoticeDeps deps);

	//20 秒後から 1 分ごと
	void start();
	void stop() { task_.stop(); }

	void run_at(std::int64_t now_ms);

private:
	const NoticeDeps deps_;
	runtime::PeriodicTask task_;
};

}
