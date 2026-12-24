// Domain: web-frontend
#pragma once
//日記と週報の、書いている様子
#include <set>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

//待ち行列にある (動いているものも含む) 日記の日付と、週報の月曜
struct WritingQueue {
	std::set<std::string> days;
	std::set<std::string> weeks;

	[[nodiscard]] static WritingQueue read(const Visit& visit);
};

//書いているかどうかは、DB の status ではなく待ち行列で決める。
//日記の無い日にメモを保存すると、書いていないのに status が "pending" の行ができるため
struct WritingState {
	std::string status;			//"absent"・"done"・"error"
	bool is_writing = false;

	[[nodiscard]] static WritingState of(const std::set<std::string>& queued, const portus::Json& entry, const std::string& date);
	[[nodiscard]] Html badge() const;
	//「作成」か「再生成」。書いている間は押せない
	[[nodiscard]] Html make_button(const std::string& action, std::string_view part) const;
	//取り直しの間隔 (秒)。書いていなければ空
	[[nodiscard]] std::string_view refresh_seconds() const { return is_writing ? "3" : ""; }
};

}
