// Domain: llm-observatory
#pragma once
//1 行に 1 つの JSON を書いた記録 (JSONL) の読み方 (server/llm-usage/jsonl.ts)
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include <portus/json.hpp>

#include "runtime/stop.hpp"

namespace memoria::server::llm_usage {

//オブジェクトの行だけを、書かれた順に渡す。読めない行 (書きかけの最後の行など) は飛ばす。
//開けなければ std::runtime_error、停止は runtime::Stopped
void for_each_row(const std::string& path, const runtime::StopFlag& stop, const std::function<void(const portus::Json&)>& visit);

//前後の空白を除いた文字列。空か、文字列でなければ nullopt
[[nodiscard]] std::optional<std::string> text_of(const portus::Json& value);
//0 以上の整数にする。数でなければ 0
[[nodiscard]] double count_of(const portus::Json& value);

struct WrittenTime {
	std::string text;
	std::int64_t ms = 0;
};
//読めなければ nullopt
[[nodiscard]] std::optional<WrittenTime> time_of(const portus::Json& value);

//ファイルの名前の、最後の . より前
[[nodiscard]] std::string file_id(const std::string& path);

}
