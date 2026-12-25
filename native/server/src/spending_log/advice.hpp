// Domain: spending-log
#pragma once
//消費の傾向の助言を 1 つ作って残す (server/spending-log/advice.ts)
#include <cstdint>
#include <string>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "db/shared_database.hpp"
#include "spending_log/range_query.hpp"

namespace memoria::server::spending_log {

//本人が同意していない
class NoConsent : public chains::Failure {
public:
	explicit NoConsent(const std::string& message) : chains::Failure("no-consent", false, message) {}
};

struct AdviceRequest {
	DateRange range;
	std::string currency;
};

//LLM の返事を待つので、DB の鍵を離して呼ぶ。step の下に、集計と作文の単位を足す。失敗は std::exception
[[nodiscard]] portus::Json make_advice(db::SharedDatabase& database, const AdviceRequest& request, chains::Step& step);

//新しい順に 20 件
[[nodiscard]] portus::Json list_advice(db::Database& db);

}
