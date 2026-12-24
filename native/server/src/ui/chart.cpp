// Domain: web-frontend
#include "ui/chart.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "ui/format.hpp"

namespace memoria::server::ui {

namespace {

//SVG の中の座標。幅は画面に合わせて伸び縮みする
constexpr double kWidth = 720;
constexpr double kHeight = 220;
constexpr double kLeft = 44;
constexpr double kRight = 20;		//右端の日付の半分
constexpr double kTop = 12;
constexpr double kBottom = 26;
constexpr int kGridLines = 4;
constexpr std::size_t kMostLabels = 8;

std::string place(double at) {
	return fixed(at, 1);
}

//目盛りの上の端。1・2・5 × 10^n のきりのよい数を 4 つ重ねた高さ
double top_of_scale(double highest) {
	if (!(highest > 0)) return kGridLines;
	const double step = highest / kGridLines;
	const double unit = std::pow(10, std::floor(std::log10(step)));
	for (const double nice : { 1.0, 2.0, 5.0 }) {
		if (step <= nice * unit) return nice * unit * kGridLines;
	}
	return 10 * unit * kGridLines;
}

std::string short_number(double value) {
	return value == std::floor(value) ? grouped(value) : plain(portus::Json(std::round(value * 100) / 100));
}

class Drawing {
public:
	Drawing(std::span<const std::string> labels, double top, std::string_view unit) : labels_(labels), top_(top), unit_(unit) {}

	[[nodiscard]] Html grid() const {
		Html out;
		for (int line = 0; line <= kGridLines; ++line) {
			const double value = top_ * line / kGridLines;
			out += html(R"(<line class="{}" x1="{}" x2="{}" y1="{}" y2="{}"></line><text x="{}" y="{}" text-anchor="end">{}</text>)",
				line == 0 ? "axis" : "grid", place(kLeft), place(kWidth - kRight), place(y(value)), place(y(value)), place(kLeft - 6), place(y(value) + 4), short_number(value));
		}
		const std::size_t every = std::max<std::size_t>(1, (labels_.size() + kMostLabels - 1) / kMostLabels);
		for (std::size_t at = 0; at < labels_.size(); at += every) {
			out += html(R"(<text x="{}" y="{}" text-anchor="middle">{}</text>)", place(x(at)), place(kHeight - 8), labels_[at]);
		}
		return out;
	}

	[[nodiscard]] Html line(const Line& line, std::string_view style) const {
		std::string path;
		Html dots;
		bool is_drawing = false;
		for (std::size_t at = 0; at < std::min(line.values.size(), labels_.size()); ++at) {
			const std::optional<double>& value = line.values[at];
			if (!value) {
				is_drawing = false;
				continue;
			}
			path += (is_drawing ? "L" : "M") + place(x(at)) + " " + place(y(*value));
			is_drawing = true;
			dots += html(R"(<circle class="dot {}" cx="{}" cy="{}" r="3"><title>{} {}: {}{}</title></circle>)", style, place(x(at)), place(y(*value)), labels_[at], line.name, short_number(*value), unit_);
		}
		return html(R"(<path class="line {}" d="{}"></path>{})", style, path, dots);
	}

private:
	[[nodiscard]] double x(std::size_t at) const {
		const double room = kWidth - kLeft - kRight;
		return labels_.size() < 2 ? kLeft + room / 2 : kLeft + room * static_cast<double>(at) / static_cast<double>(labels_.size() - 1);
	}
	[[nodiscard]] double y(double value) const { return kHeight - kBottom - (kHeight - kTop - kBottom) * value / top_; }

	std::span<const std::string> labels_;
	double top_;
	std::string_view unit_;
};

}

Html bar_list(std::span<const Bar> bars) {
	double highest = 0;
	for (const Bar& bar : bars) highest = std::max(highest, bar.value);
	Html out;
	for (const Bar& bar : bars) {
		const Html name = bar.link.empty() ? html("{}", bar.label) : html(R"(<a href="{}">{}</a>)", Link(bar.link), bar.label);
		out += html(R"(<dt title="{}">{}</dt><dd><progress max="{}" value="{}"></progress></dd><dd class="value">{}</dd>)",
			bar.label, name, plain(portus::Json(highest > 0 ? highest : 1)), plain(portus::Json(std::max(0.0, bar.value))), bar.text);
	}
	return html(R"(<dl class="bars">{}</dl>)", out);
}

Html line_chart(std::span<const std::string> labels, std::span<const Line> lines, std::string_view unit) {
	double highest = 0;
	for (const Line& line : lines) {
		for (const std::optional<double>& value : line.values) highest = std::max(highest, value.value_or(0));
	}
	const Drawing drawing(labels, top_of_scale(highest), unit);
	Html drawn;
	Html names;
	for (std::size_t at = 0; at < lines.size(); ++at) {
		const std::string_view style = at == 0 ? "" : "second";
		drawn += drawing.line(lines[at], style);
		names += html(R"(<span class="legend {}">{}</span>)", style, lines[at].name);
	}
	return html(R"(<figure class="chart-box"><svg class="chart" viewbox="0 0 {} {}" role="img">{}{}</svg><figcaption>{}</figcaption></figure>)", place(kWidth), place(kHeight), drawing.grid(), drawn, lines.size() > 1 ? names : Html());
}

}
