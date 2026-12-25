// Domain: home-presence-notice
#pragma once
//知らせの文と、決まりに沿った送信 (server/home-presence/message.ts・engine.ts)
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <portus/log.hpp>

#include "chains/work.hpp"
#include "db/shared_database.hpp"
#include "home_presence/destinations.hpp"
#include "home_presence/settings.hpp"

namespace memoria::server::home_presence {

[[nodiscard]] const char* default_message(Event event);
//一言と、タスクの一覧。LINE でも読めるように飾りは付けない
[[nodiscard]] std::string notice_text(const Rule& rule, const std::vector<portus::Json>& tasks);

struct NoticeDeps {
	db::SharedDatabase& database;
	std::function<std::vector<portus::Json>(const tasks::Filter& filter, std::int64_t now_ms)> select_tasks;
	Senders senders;
	portus::Logger log;
};

struct Outcome {
	std::size_t task_count = 0;
	std::vector<SendResult> results;		//空なら、送らないと決めた
	[[nodiscard]] bool is_sent() const;		//1 つでも届いた
};

enum class WhenEmpty { follow_rule, send };		//当たるタスクが無いとき
//DB の鍵を離して呼ぶ (Actio と送り先の返事を待つ)。タスクを読めなければ std::exception
[[nodiscard]] Outcome send_rule(const NoticeDeps& deps, const Rule& rule, WhenEmpty when_empty, std::int64_t now_ms);

//同じことを、step の下の単位に分け、送り先へ並べて送る。1 つも届かなければ chains::Failure
[[nodiscard]] Outcome send_rule(const NoticeDeps& deps, const Rule& rule, std::int64_t now_ms, chains::Step& step);

//event に当たる決まりを、すべて送る。1 つの失敗で、ほかを止めない
void announce(const NoticeDeps& deps, Event event, std::int64_t now_ms);

}
