// Domain: web-frontend
#pragma once
//LLM の画面で選んでいるもの。番地のクエリと行き来する
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::llm_screen {

inline constexpr const char* kPath = "/ui/llm";
inline constexpr const char* kRemainingPath = "/ui/llm/remaining";

struct LlmPlace {
	std::string from;			//集計する期間 (日本時間の日付)。空なら直近 7 日
	std::string to;
	std::string span;			//残量のグラフの長さ ("1w" など)。空なら 1 週間
	std::string start;			//残量のグラフのはじめ (日本時間の "2026-01-02T03:04")。空なら直近まで

	[[nodiscard]] static LlmPlace read(const Visit& visit);
	[[nodiscard]] std::string address(const std::string& path = kPath) const;
	[[nodiscard]] LlmPlace with_start(std::string value) const;
};

}
