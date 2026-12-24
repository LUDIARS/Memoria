// Domain: web-frontend
#pragma once
//グラフ。サーバで SVG と <progress> にするので、JS は要らない。地図や動く図のように、触って動かすものだけ JS で描く
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ui/page.hpp"

namespace memoria::server::ui {

//横棒。名前ごとの量 (分類・ドメイン・費用)
struct Bar {
	std::string label;
	double value = 0;
	std::string text;		//棒の右に出す値 ("12 件")
	std::string link = {};	//空でなければ、名前を押すとこの画面 ("/ui/…") を開く
};
[[nodiscard]] Html bar_list(std::span<const Bar> bars);

//折れ線。日ごとの推移。点の上に乗せると値が出る
struct Line {
	std::string name;
	std::vector<std::optional<double>> values;		//labels と同じ数。無い日は nullopt (線が切れる)
};
//2 本まで色を分ける。unit は値の後ろに付ける文字 ("件")
[[nodiscard]] Html line_chart(std::span<const std::string> labels, std::span<const Line> lines, std::string_view unit = {});

}
