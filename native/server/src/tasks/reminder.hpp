// Domain: task-management
#pragma once
//毎日、設定した時刻に、残っているタスクを知らせる (server/lib/scheduler.ts の startTaskReminderInterval)
#include <cstdint>
#include <string>
#include <vector>

#include <portus/log.hpp>

#include "push/notice.hpp"
#include "runtime/periodic_task.hpp"
#include "tasks/actio_tasks.hpp"

namespace memoria::server::tasks {

struct ReminderDeps {
	db::SharedDatabase& database;
	const ActioTasks& tasks;
	push::Notify notify;
	runtime::StopFlag stop;
	portus::Logger log;
};

//「todo: 3 件, 進行中: 1 件」と、はじめの 5 件の題名
[[nodiscard]] std::string reminder_text(const std::vector<portus::Json>& tasks);

class Reminder {
public:
	explicit Reminder(ReminderDeps deps);

	void start();
	void stop() { task_.stop(); }

	//now が設定した時刻 (分まで) で、今日の分がまだなら知らせる
	void run_at(std::int64_t now_ms);

private:
	void send(const std::string& text, const std::string& nuntius_url) const;

	const ReminderDeps deps_;
	runtime::PeriodicTask task_;		//上のものを使うので最後に置く
};

}
