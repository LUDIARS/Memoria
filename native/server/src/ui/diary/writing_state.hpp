// Domain: web-frontend
#pragma once
//日記と週報の、書いている様子
#include <map>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/following.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

//書いているものの日付と、その仕事を見るチェーンの番号
using Writings = std::map<std::string, std::string>;

//待ち行列にある (動いているものも含む) 日記の日付と、週報の月曜
struct WritingQueue {
	Writings days;
	Writings weeks;

	[[nodiscard]] static WritingQueue read(const Visit& visit);
};

//書いているかどうかは、DB の status ではなく待ち行列で決める。
//日記の無い日にメモを保存すると、書いていないのに status が "pending" の行ができるため
struct WritingState {
	std::string status;			//"absent"・"done"・"error"
	bool is_writing = false;
	Following writing = {};

	[[nodiscard]] static WritingState of(const Writings& writings, const portus::Json& entry, const std::string& date);
	[[nodiscard]] Html badge() const;
	//「作成」か「再生成」。書いている間は押せない
	[[nodiscard]] Html make_button(const std::string& action, std::string_view part) const;
};

//writings のどれかが終わるのを待つ場所の印
[[nodiscard]] Following follow_all(const Writings& writings, std::string_view seconds);

}
