// Domain: web-frontend
#pragma once
//画面のタブの一覧。並びは今の画面と同じ
#include <span>
#include <string>
#include <string_view>

namespace memoria::server::ui {

struct SubTab {
	std::string_view id;		//番地に使う: /ui/<タブ>/<id>
	std::string_view label;
};

struct Tab {
	std::string_view id;		//番地に使う: /ui/<id>
	std::string_view label;
	std::string_view short_label;		//狭い画面
	std::span<const SubTab> subs = {};
	bool is_in_bar = true;		//設定は右上のボタンから開く
};

[[nodiscard]] std::span<const Tab> tabs();
//無ければ nullptr
[[nodiscard]] const Tab* find_tab(std::string_view id);
//開いたときに出す画面の番地。中のタブがあれば、その最初のもの
[[nodiscard]] std::string home_of(const Tab& tab);

inline constexpr std::string_view kFirstTab = "database";

}
