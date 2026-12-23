#pragma once
//日記と週報の、書いている様子
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

//書いている間の取り直しの間隔 (秒)
inline constexpr std::string_view kWritingRefreshSeconds = "3";

struct WritingState {
	std::string status;			//"absent"・"pending"・"done"・"error"
	bool is_writing = false;	//待ち行列に入っているだけの間も含む

	//entry は日記か週報の 1 件。行列の仕事のうち、key の値が date のものを見る
	[[nodiscard]] static WritingState of(const Visit& visit, const portus::Json& entry, std::string_view key, const std::string& date);
	[[nodiscard]] Html badge() const;
	//「作成」か「再生成」。書いている間は押せない
	[[nodiscard]] Html make_button(const std::string& action, std::string_view part) const;
	[[nodiscard]] std::string_view refresh_seconds() const { return is_writing ? kWritingRefreshSeconds : ""; }
};

}
