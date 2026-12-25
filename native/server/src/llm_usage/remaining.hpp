// Domain: llm-observatory
#pragma once
//契約の残量の推移を Concordia から読む (server/llm-usage/remaining.ts)。鍵は読まず、トークンの数から残りを推し量らない
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>

#include <portus/json.hpp>

#include "chains/work.hpp"
#include "config.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::llm_usage {

//指定の間違い (400)
class InvalidSpan : public std::runtime_error {
public:
	using std::runtime_error::runtime_error;
};
//そのまま画面に出してよい理由。ほかの失敗の文には番地が入ることがある
class RemainingRefusal : public chains::Failure {
public:
	using chains::Failure::Failure;
};

struct Span {
	std::string range;		//"3m"・"1m"・"1w"・"1d"・"1h"
	std::int64_t from = 0;		//秒
	std::int64_t to = 0;
	std::int64_t now = 0;
};

//書いていない項目は、直近 1 週間。違えば InvalidSpan
[[nodiscard]] Span parse_span(const std::optional<std::string>& range, const std::optional<std::string>& from, std::int64_t now_ms);

//聞きに行く先が使えない理由。使えるなら nullopt
[[nodiscard]] std::optional<std::string> why_no_remaining(const EnvLookup& env);

//画面が使う項目だけを写して返す。失敗は std::exception、停止は runtime::Stopped
[[nodiscard]] portus::Json fetch_remaining(const Span& span, const EnvLookup& env, const runtime::StopFlag& stop);

//チェーンの封筒に入る形にした写し。点を契約ごとに間引き (終わりの点は残す)、割合を文字列に、時刻を整数にする
[[nodiscard]] portus::Json remaining_for_chain(portus::Json view);

}
