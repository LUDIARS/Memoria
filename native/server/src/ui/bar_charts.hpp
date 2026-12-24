// Domain: web-frontend
#pragma once
//縦棒と、積み上げの横棒。chart.hpp と同じく、サーバで SVG にする。使う画面は Page::styles に "bar-charts.css" を足す
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "ui/chart.hpp"
#include "ui/page.hpp"

namespace memoria::server::ui {

//縦棒。時間帯ごとの数など。2 本まで並べる。桁の違う 2 つを並べて見るため、高さは 1 本ごとに、自分のいちばん大きい値に合わせる
[[nodiscard]] Html column_chart(std::span<const std::string> labels, std::span<const Line> series, std::string_view unit = {});

inline constexpr std::size_t kStackColors = 8;

//積み上げの横棒 1 本 (1 日など)
struct Stack {
	std::string label;
	std::vector<double> values;			//names と同じ順
	std::vector<std::string> hints;		//値ごとの、上に乗せると出る文字
	std::string text;					//棒の右に出す合計
};
//names は段の名前。色は kStackColors 通り
[[nodiscard]] Html stacked_bars(std::span<const std::string> names, std::span<const Stack> stacks);

}
