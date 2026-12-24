// Domain: spending-log
#pragma once
//期間と通貨の指定の読み方 (server/spending-log/router-deps.ts)
#include <cstdint>
#include <optional>
#include <string>
#include <variant>

#include <portus/http.hpp>

#include "js/shape_check.hpp"

namespace memoria::server::spending_log {

inline constexpr const char* kDefaultCurrency = "JPY";		//支出が 1 件も無いとき

struct DateRange {
	std::string from;
	std::string to;
};

//書いていない項目は nullopt
struct AskedRange {
	std::optional<std::string> from;
	std::optional<std::string> to;
	std::optional<std::string> currency;
};

//クエリの、名前を挙げた項目だけのオブジェクト (js::ShapeChecker で調べるため)
[[nodiscard]] portus::Json query_fields(const portus::RequestContext& ctx, std::initializer_list<const char*> names);
//本文の JSON。空なら空のオブジェクト。読めなければ nullopt
[[nodiscard]] std::optional<portus::Json> read_body(const portus::RequestContext& ctx);

//date_from と date_to。書いてあれば形を確かめる
[[nodiscard]] AskedRange read_dates(js::ShapeChecker& check, const js::Spot& at);
//上の 2 つと currency
[[nodiscard]] AskedRange read_range(js::ShapeChecker& check, const js::Spot& at);

//書いていない側は、直近 30 日の端。前後が逆か、長すぎれば断る理由の文
[[nodiscard]] std::variant<DateRange, std::string> resolve_range(const AskedRange& asked, std::int64_t now_ms);

[[nodiscard]] portus::Reply refusal(const js::ShapeChecker& check);

}
