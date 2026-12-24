// Domain: web-frontend
#pragma once
//フォームを送ったあと、次に開く画面へ渡すひと言。短い間だけのクッキーに入れ、1 度出したら消す
#include <optional>
#include <string>

#include <portus/http.hpp>

#include "ui/markup.hpp"

namespace memoria::server::ui {

struct Notice {
	std::string text;
	bool is_warning = false;
};

[[nodiscard]] std::optional<Notice> read_notice(const portus::RequestContext& ctx);

//set-cookie の値
[[nodiscard]] std::string notice_cookie(const Notice& notice);
[[nodiscard]] std::string expired_notice_cookie();

//画面の下に浮かぶ帯。何も無くても、JS が差し替えられるよう枠は出す
[[nodiscard]] Html notice_area(const std::optional<Notice>& notice);

}
