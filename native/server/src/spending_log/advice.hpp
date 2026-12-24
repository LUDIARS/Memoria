// Domain: spending-log
#pragma once
//消費の傾向の助言を 1 つ作って残す (server/spending-log/advice.ts)
#include <cstdint>
#include <stdexcept>
#include <string>

#include <portus/json.hpp>

#include "db/shared_database.hpp"
#include "runtime/stop.hpp"
#include "spending_log/range_query.hpp"

namespace memoria::server::spending_log {

//本人が同意していない
class NoConsent : public std::runtime_error {
public:
	using std::runtime_error::runtime_error;
};

struct AdviceRequest {
	DateRange range;
	std::string currency;
};

//LLM の返事を待つので、DB の鍵を離して呼ぶ。失敗は std::exception
[[nodiscard]] portus::Json make_advice(db::SharedDatabase& database, const AdviceRequest& request, const runtime::StopFlag& stop);

//新しい順に 20 件
[[nodiscard]] portus::Json list_advice(db::Database& db);

}
