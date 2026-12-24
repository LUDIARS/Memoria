// Domain: daily-briefing
#pragma once
//事業ごとの非公開ロードマップ (LUDIARS_ROOT/roadmap-*) を 1 つの進み具合にまとめる (server/roadmap/aggregate.ts)
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include <portus/json.hpp>

namespace memoria::server::roadmap {

//month は "YYYY-MM"。無ければ今月。root が無ければ std::runtime_error。壊れたリポは errors に入れて続ける
[[nodiscard]] portus::Json aggregate(const std::filesystem::path& root, const std::optional<std::string>& month, std::int64_t now_ms);

//"YYYY-MM" の形か
[[nodiscard]] bool is_month(std::string_view text);

}
