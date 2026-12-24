// Domain: web-frontend
#pragma once
//どのタブでも使う、画面の小さな部品
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "ui/address.hpp"
#include "ui/markup.hpp"
#include "ui/page.hpp"

namespace memoria::server::ui {

//Screens::act が「先に確かめる」と読む隠し欄の名前
inline constexpr std::string_view kConfirmField = "confirm";

[[nodiscard]] Html hidden_field(std::string_view name, std::string_view value);
//フォームに入れると、送る前に question を出して確かめる。消す操作には必ず付ける。
//いつもは JS の窓で、JS が動いていないときは確かめの画面で聞く
[[nodiscard]] Html confirm_field(std::string_view question);

struct Button {
	std::string action;							//送り先 ("/ui/…")
	std::string_view label;
	std::string_view style = "ghost";			//"" (強い色)・"ghost"・"danger"
	std::string_view question = {};				//空でなければ、先に確かめる
	std::vector<QueryItem> fields = {};			//一緒に送る値
	std::string_view part = "screen detail";	//押したあとに差し替える場所の id (空白で区切る)
	std::string_view waiting = {};				//空でなければ、返事を待つ間のボタンの文字
};
//押すと 1 つのことをするボタン (1 つのフォームになる。フォームの中には置けない)
[[nodiscard]] Html action_button(const Button& button);

//<select> の中身
struct Choice {
	std::string_view value;
	std::string_view label;
};
[[nodiscard]] Html choices(std::span<const Choice> items, std::string_view chosen);

//何も無いときの文
[[nodiscard]] Html empty_note(std::string_view text);
//小さな印 (分類や状態)。style は "plain"・"good"・"busy"・"bad"
[[nodiscard]] Html badge(std::string_view text, std::string_view style = "plain");

//右の枠 (Page::detail) の中身。close は閉じたときに開く画面
[[nodiscard]] Html detail_panel(std::string_view title, const std::string& close, const Html& body);

//浮かぶ窓 (Page::popup) の中身。開くリンクには data-part="popup" を付ける。close は JS が動かないときに戻る画面
[[nodiscard]] Html popup_box(std::string_view title, const std::string& close, const Html& body);

//ページ送り。続きは list の id の場所へ足される。next は続きの画面の番地
struct More {
	std::string_view list;
	std::string next;
	std::size_t shown = 0;		//ここまでの件数
	std::size_t total = 0;
};
[[nodiscard]] Html more_bar(const More& more);

//「◀ 日付 ▶ 今日」。path?date=… を開く。part を書くと、その id の場所だけを差し替える (地図を作り直さないときなど)
[[nodiscard]] Html day_bar(const std::string& path, std::string_view date, std::string_view part = {});

}
