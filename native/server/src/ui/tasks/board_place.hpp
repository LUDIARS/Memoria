// Domain: web-frontend
#pragma once
//タスクの画面の見ている場所 (これからか済みか・分類・開いているもの)。番地のクエリと行き来する
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::task_screen {

inline constexpr const char* kFront = "/ui/tasks";				//枠だけを先に出す入り口
inline constexpr const char* kBoard = "/ui/tasks/board";		//中身まで入った画面

struct BoardPlace {
	bool shows_done = false;
	bool is_uncategorized = false;		//分類の付いていないものだけ
	std::string category;
	std::string opened;					//開いているタスクの番号。"new" は追加のフォーム

	[[nodiscard]] static BoardPlace read(const Visit& visit);
	//フォームを押したときに開いていた場所
	[[nodiscard]] static BoardPlace read_opened(const Visit& visit);
	[[nodiscard]] std::string address() const;

	[[nodiscard]] BoardPlace with_done(bool is_done) const;
	[[nodiscard]] BoardPlace with_category(std::string name) const;		//空なら全部
	[[nodiscard]] BoardPlace with_uncategorized() const;
	[[nodiscard]] BoardPlace with_opened(std::string id) const;
};

}
