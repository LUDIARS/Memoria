// Domain: memo-and-diary
#pragma once
//保存したページの要約と分類を LLM に頼む (server/claude.ts)
#include <string>
#include <string_view>

#include "bookmarks/store.hpp"
#include "llm/runner.hpp"
#include "runtime/stop.hpp"

namespace memoria::server::bookmarks {

//要約に使う本文。画面に出ない要素を除き、続く空白と空行を詰める
[[nodiscard]] std::string page_text(std::string_view html);

struct SummarySource {
	std::string url;
	std::string title;
	std::string text;		//本文 (page_text)
};
//失敗は std::exception (文面は画面に出る。枠を超えたら llm::BudgetExhausted)、stop での打ち切りは runtime::Stopped
[[nodiscard]] Summary summarize(llm::Runner& llm, const SummarySource& page, const runtime::StopFlag& stop);

}
