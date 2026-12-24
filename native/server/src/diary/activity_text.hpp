// Domain: memo-and-diary
#pragma once
//活動の記録 (metrics の activity) を、LLM への依頼文と日記の本文に載せる文にする
#include <optional>
#include <string>

#include <portus/json.hpp>

namespace memoria::server::diary {

//"git commit 3 件 / Claude Code 指示 5 件"。どちらも無ければ全部の件数。1 件も無ければ nullopt
[[nodiscard]] std::optional<std::string> activity_counts(const portus::Json& activity);

//作業内容の材料: "09:05 [git] Memoria: 直し"。古い順。1 件も無ければ空
[[nodiscard]] std::string activity_timeline(const portus::Json& activity);

//ハイライトの材料: 件数と、古い順に 30 件まで
[[nodiscard]] std::string activity_text(const portus::Json& activity);

//日記の本文に載せる節: 件数と、新しい順に 10 件まで。1 件も無ければ空
[[nodiscard]] std::string activity_section(const portus::Json& activity);

}
