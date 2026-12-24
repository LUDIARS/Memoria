// Domain: web-frontend
#pragma once
//1 枚の画面の中身。まわりの骨組み (見出し・タブ・ヘルプ・通知の帯) は frame が付ける
#include <string>
#include <string_view>
#include <vector>

#include "ui/markup.hpp"

namespace memoria::server::ui {

//画面が読み込んでよい、よそのサイト
enum class Outside {
	nothing,
	google_maps,
};

struct Page {
	std::string_view tab = {};						//tab_list の id
	std::string_view sub = {};						//中のタブの id。無ければ空
	std::string title = {};							//空なら、タブの名前
	Html body = {};
	Html detail = {};								//右に開く枠 (狭い画面では全面)。parts の detail_panel で作る
	Html popup = {};								//まん中に浮かぶ小さな窓。parts の popup_box で作る
	std::vector<std::string_view> styles = {};		//このタブだけの CSS ("dig.css")。native/server/ui/assets/ に置く
	std::vector<std::string_view> scripts = {};		//このタブだけの JS ("dig.js")。同じ所に置く
	Html help = {};									//「💡 ヘルプ」の中身。空なら、ヘルプを出さない
	Outside outside = Outside::nothing;
	int status = 200;
};

}
