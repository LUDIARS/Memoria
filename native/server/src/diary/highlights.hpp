// Domain: memo-and-diary
#pragma once
//日記の「ハイライト」の依頼文と、できあがりの本文
#include <string>

#include <portus/json.hpp>

namespace memoria::server::diary {

struct DayStory {
	std::string date;
	const portus::Json& metrics;		//aggregate_day (Lists::all)
	const portus::Json& github;			//{ repos, total }
	std::string work_content;
};

//notes は利用者のメモ。無ければ空
[[nodiscard]] std::string highlights_prompt(const DayStory& day, const std::string& notes);

//画面とほかの機能 (週報・検索など) が読む、1 日の全部をまとめた文。weather は weather_section の節
[[nodiscard]] std::string day_report(const DayStory& day, const std::string& weather, const std::string& highlights);

//依頼文の終わりに、いつものメモと、この回だけの指示を足す
[[nodiscard]] std::string with_requests(std::string prompt, const std::string& standing_memo, const std::string& this_time);

}
