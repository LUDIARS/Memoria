// Domain: web-frontend
#pragma once
//設定の画面の欄。値は今の設定で埋めて出す
#include <initializer_list>
#include <string>
#include <string_view>

#include <portus/json.hpp>

#include "ui/form.hpp"
#include "ui/markup.hpp"

namespace memoria::server::ui {

[[nodiscard]] Html check_field(std::string_view name, std::string_view label, bool is_on);

struct TextField {
	std::string_view name;
	std::string_view label;
	std::string value;
	std::string_view placeholder = {};
};
[[nodiscard]] Html text_field(const TextField& field);

struct NumberField {
	std::string_view name;
	std::string_view label;
	std::string value;
	std::string_view min;
	std::string_view max;
	std::string_view step = "1";
	std::string_view placeholder = {};
};
[[nodiscard]] Html number_field(const NumberField& field);

//鍵やトークンの欄。いまの値は画面に出さず、あるかないかだけを見せる。空のまま送れば、いまの値が残る
struct SecretField {
	std::string_view name;
	std::string_view label;
	bool is_set = false;
	std::string_view placeholder = {};
	std::string_view missing = "未設定";		//無いときの文
};
[[nodiscard]] Html secret_field(const SecretField& field);

//見出しと「保存」の付いた 1 つのフォーム。押すと、part の場所だけを差し替える (書かなければ、この枠)
struct SettingForm {
	std::string_view id;
	std::string_view title;
	std::string action;
	std::string_view part = {};
	Html fields;
	Html after = {};		//フォームの下に置くもの (試し送りのボタンなど)
	bool reloads = false;	//枠だけを差し替えず、画面を開き直す (タブの並びなど、枠の外も変わるとき)
};
[[nodiscard]] Html setting_form(const SettingForm& form);

//チェックの欄の全部を { 名前: 真偽 } にする。付いていない欄は送られてこないので、名前を並べて渡す
[[nodiscard]] portus::Json checks_of(const Form& form, std::initializer_list<const char*> names);
//数の欄。空と、数でないものは入れない (= いまの値のまま)
void add_number(portus::Json& body, const Form& form, const char* name);

//1 度だけ見せる鍵。応答は控えに残らないよう、no-store を付けて返すこと
[[nodiscard]] Html shown_once(std::string_view value, std::string_view explanation);

}
