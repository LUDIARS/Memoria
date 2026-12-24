// Domain: web-frontend
#pragma once
//Actio から読んだタスクを、画面に並べる形に分けたもの
#include <map>
#include <string>
#include <vector>

#include <portus/json.hpp>

#include "ui/tasks/board_place.hpp"
#include "ui/visit.hpp"

namespace memoria::server::ui::task_screen {

inline constexpr int kMostTasks = 200;		//API が 1 度に返す上限。済んでいないものから並ぶ

struct Board {
	BoardPlace place;
	std::vector<portus::Json> goals;
	std::vector<portus::Json> due_now;				//今日が期限・期限切れ・期日の無いもの
	std::vector<portus::Json> later;
	std::map<std::string, int> counts;				//分類ごとの、済んでいないものの数
	int unfinished = 0;
	int uncategorized = 0;
	std::vector<std::string> category_choices;		//フォームの候補。登録したものとリポ
	portus::Json opened;							//開いているタスク。無ければ null
	bool is_cut = false;							//上限に届いて、出ていないものがある
};

//Actio が答えなければ Refused
[[nodiscard]] Board read_board(const Visit& visit, BoardPlace place);

//"a, b ,a" → a と b
[[nodiscard]] std::vector<std::string> categories_of(const portus::Json& task);
[[nodiscard]] bool is_goal(const portus::Json& task);
[[nodiscard]] bool is_done(const portus::Json& task);

}
