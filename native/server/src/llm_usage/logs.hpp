// Domain: llm-observatory
#pragma once
//Claude Code と Codex が残す記録から、返事ごとの使用量を読む (server/llm-usage/{claude,codex}-log-parser.ts)
#include <string>

#include "llm_usage/usage.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::llm_usage {

//読み方を変えて、同じ記録から違う値が出るようになったら増やす。前の版で読んだ記録は読み直される
inline constexpr int kParserVersion = 3;

//cutoff_ms より前の返事は入れない。開けなければ std::runtime_error、停止は runtime::Stopped
[[nodiscard]] ParsedLog read_claude_log(const std::string& path, double cutoff_ms, const runtime::StopFlag& stop);
[[nodiscard]] ParsedLog read_codex_log(const std::string& path, double cutoff_ms, const runtime::StopFlag& stop);
[[nodiscard]] ParsedLog read_log(const LogFile& file, double cutoff_ms, const runtime::StopFlag& stop);

}
