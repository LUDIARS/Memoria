// Domain: web-frontend
#include "ui/bar_charts.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "ui/format.hpp"

namespace memoria::server::ui {

namespace {

//SVG の中の座標。幅は画面に合わせて伸び縮みする
constexpr double kWidth = 720;
constexpr double kHeight = 160;
constexpr double kTop = 16;
constexpr double kBottom = 22;
constexpr double kGap = 4;			//となりの時間帯との間
constexpr double kLabelHeight = 11;
constexpr double kStackWidth = 1000;

double highest_of(const Line& line) {
	double highest = 0;
	for (const std::optional<double>& value : line.values) highest = std::max(highest, value.value_or(0));
	return highest;
}

struct Column {
	double left = 0;
	double width = 0;
	double height = 0;
	double value = 0;
	bool has_label = true;
};

Html draw(const Column& column, std::string_view style, const std::string& hint) {
	const double top = kHeight - kBottom - column.height;
	const Html label = !column.has_label ? Html() : html(R"(<text x="{}" y="{}" text-anchor="middle">{}</text>)", fixed(column.left + column.width / 2, 1), fixed(top - 3, 1), grouped(column.value));
	return html(R"(<rect class="bar {}" x="{}" y="{}" width="{}" height="{}"><title>{}</title></rect>{})", style, fixed(column.left, 1), fixed(top, 1), fixed(column.width, 1), fixed(column.height, 1), hint, label);
}

std::string color_class(std::size_t at) {
	return "c" + std::to_string(at % kStackColors);
}

}

Html column_chart(std::span<const std::string> labels, std::span<const Line> series, std::string_view unit) {
	if (labels.empty() || series.empty()) return {};
	const double cell = kWidth / static_cast<double>(labels.size());
	const double width = (cell - kGap) / static_cast<double>(series.size());
	Html drawn;
	for (std::size_t at = 0; at < labels.size(); ++at) {
		drawn += html(R"(<text x="{}" y="{}" text-anchor="middle">{}</text>)", fixed(cell * (static_cast<double>(at) + 0.5), 1), fixed(kHeight - 7, 1), labels[at]);
	}
	Html names;
	std::vector<double> neighbors(labels.size(), 0);		//左どなりの棒の高さ
	for (std::size_t index = 0; index < series.size(); ++index) {
		const Line& line = series[index];
		const double highest = highest_of(line);
		const std::string_view style = index == 0 ? "" : "second";
		names += html(R"(<span class="legend {}">{}</span>)", style, line.name);
		for (std::size_t at = 0; at < std::min(labels.size(), line.values.size()); ++at) {
			const double value = line.values[at].value_or(0);
			if (!(value > 0)) continue;
			const double height = value / highest * (kHeight - kTop - kBottom);
			//数字が左どなりの数字に重なる高さなら、書かない (棒に乗せれば出る)
			const bool has_label = neighbors[at] <= 0 || std::abs(height - neighbors[at]) > kLabelHeight;
			neighbors[at] = height;
			drawn += draw({ .left = cell * static_cast<double>(at) + kGap / 2 + width * static_cast<double>(index), .width = width, .height = height, .value = value, .has_label = has_label },
				style, labels[at] + " " + line.name + ": " + grouped(value) + std::string(unit));
		}
	}
	return html(R"(<figure class="chart-box"><svg class="chart columns" viewbox="0 0 {} {}" role="img"><line class="axis" x1="0" x2="{}" y1="{}" y2="{}"></line>{}</svg><figcaption>{}</figcaption></figure>)",
		fixed(kWidth, 0), fixed(kHeight, 0), fixed(kWidth, 0), fixed(kHeight - kBottom, 0), fixed(kHeight - kBottom, 0), drawn, names);
}

Html stacked_bars(std::span<const std::string> names, std::span<const Stack> stacks) {
	double highest = 0;
	for (const Stack& stack : stacks) {
		double total = 0;
		for (const double value : stack.values) total += std::max(0.0, value);
		highest = std::max(highest, total);
	}
	Html rows;
	for (const Stack& stack : stacks) {
		double left = 0;
		Html parts;
		for (std::size_t at = 0; at < stack.values.size() && highest > 0; ++at) {
			const double width = std::max(0.0, stack.values[at]) / highest * kStackWidth;
			if (!(width > 0)) continue;
			parts += html(R"(<rect class="{}" x="{}" y="0" width="{}" height="10"><title>{}</title></rect>)", color_class(at), fixed(left, 1), fixed(width, 1), at < stack.hints.size() ? stack.hints[at] : std::string());
			left += width;
		}
		rows += html(R"(<dt>{}</dt><dd><svg class="stack" viewbox="0 0 {} 10" preserveaspectratio="none" role="img">{}</svg></dd><dd class="value">{}</dd>)", stack.label, fixed(kStackWidth, 0), parts, stack.text);
	}
	Html legend;
	for (std::size_t at = 0; at < names.size(); ++at) legend += html(R"(<span class="legend {}">{}</span>)", color_class(at), names[at]);
	return html(R"(<div class="stack-names">{}</div><dl class="bars">{}</dl>)", legend, rows);
}

}
