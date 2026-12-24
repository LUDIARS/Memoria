// Domain: memo-and-diary
#pragma once
//1 日の閲覧: 時間ごとの数と、よく見たドメイン
#include <string>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"

namespace memoria::server::diary {

struct VisitSummary {
	double total = 0;
	std::size_t unique_domains = 0;
	portus::Json hourly;			//24 個の数
	portus::Json top_domains;
	portus::Json active_hours;
	portus::Json first_at;			//無ければ null
	portus::Json last_at;
	std::size_t events = 0;			//visit_events の行の数
	std::size_t pages = 0;			//page_visits の、ドメインの読めた行の数
};

//visit_events (開くたびの 1 行) と page_visits (URL ごとの 1 行) の両方を数える。
//両方にあるページは 2 度数える (よく開いたページが上に来るように)
[[nodiscard]] VisitSummary summarize_visits(db::Database& db, const std::string& date);

}
