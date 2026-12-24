// Domain: web-frontend
#include "ui/dig/graph_layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <string>

#include <lapilli/text.hpp>

#include "ui/dig/word_counts.hpp"

namespace memoria::server::ui::dig_screen {

namespace {

constexpr double kWidth = WordGraph::kWidth;
constexpr double kHeight = WordGraph::kHeight;

//文字
constexpr double kSmallestFont = 11;
constexpr double kFontRange = 14;
constexpr double kMaxTextWidth = 88;
constexpr double kLineHeight = 1.18;
constexpr double kJapaneseWidth = 1.0;		//文字の大きさに対する、1 文字の幅
constexpr double kLatinWidth = 0.55;
constexpr double kPadX = 8;
constexpr double kPadY = 6;
constexpr double kConcretePadX = 4;

//力
constexpr int kSteps = 240;
constexpr double kSpring = 0.012;
constexpr double kSpringLength = 110;
constexpr double kFullSpringWeight = 4;
constexpr double kCenterPull = 0.0025;
constexpr double kDamping = 0.86;
constexpr double kGap = 4;
constexpr double kRepel = 600;
constexpr double kStartX = 120;
constexpr double kStartY = 90;
constexpr double kEdge = 2;		//図の端に残すすき間

struct Force {
	double x = 0;
	double y = 0;
};

//2 行まで。入りきらない分は「…」にする (全部の文字は、図の説明に出る)
std::vector<std::string> wrapped(const std::string& text, double character_width) {
	const std::u16string units = lapilli::text::to_utf16(text);
	const std::size_t most = std::max<std::size_t>(2, static_cast<std::size_t>(std::floor(kMaxTextWidth / character_width)));
	if (units.size() <= most) return { text };
	const std::u16string_view rest = std::u16string_view(units).substr(most);
	const bool is_cut = rest.size() > most;
	return { lapilli::text::to_utf8(std::u16string_view(units).substr(0, most)), lapilli::text::to_utf8(is_cut ? rest.substr(0, most - 1) : rest) + (is_cut ? "…" : "") };
}

//2 つの間の押し合い。重なっていれば強く、離れていれば距離の 2 乗で弱くなる
Force push_between(const WordNode& a, const WordNode& b, double radius_a, double radius_b) {
	double dx = a.x - b.x;
	double dy = a.y - b.y;
	double squared = dx * dx + dy * dy;
	if (squared < 0.01) {		//同じ場所なら、向きが決まらないので決めておく
		dx = 0.3;
		dy = 0.1;
		squared = 1;
	}
	const double distance = std::sqrt(squared);
	const double nearest = radius_a + radius_b + kGap;
	const double strength = distance < nearest ? (nearest - distance) * 0.5 : kRepel / squared;
	return { dx / distance * strength, dy / distance * strength };
}

void keep_inside(WordNode& node, Force& speed) {
	const auto clamp = [](double& at, double half, double end, double& moving) {
		if (at - half < kEdge) {
			at = kEdge + half;
			moving = 0;
		}
		if (at + half > end - kEdge) {
			at = end - kEdge - half;
			moving = 0;
		}
	};
	clamp(node.x, node.half_width, kWidth, speed.x);
	clamp(node.y, node.half_height, kHeight, speed.y);
}

}

void fit_labels(std::vector<WordNode>& nodes) {
	if (nodes.empty()) return;
	const double most = nodes.front().count;		//よく出る順に並んでいる
	for (WordNode& node : nodes) {
		node.font_size = kSmallestFont + kFontRange * (node.count / most);
		const double character = node.font_size * (has_japanese(node.word) ? kJapaneseWidth : kLatinWidth);
		node.lines = wrapped((node.past ? "↪ " : "") + node.word, character);
		std::size_t longest = 0;
		for (const std::string& line : node.lines) longest = std::max(longest, lapilli::text::js_length(line));
		node.half_width = static_cast<double>(longest) * character / 2 + kPadX + (node.is_concrete ? kConcretePadX : 0);
		node.half_height = static_cast<double>(node.lines.size()) * (node.font_size * kLineHeight) / 2 + kPadY;
	}
}

void arrange(WordGraph& graph) {
	std::vector<WordNode>& nodes = graph.nodes;
	std::vector<double> radii;
	for (std::size_t at = 0; at < nodes.size(); ++at) {
		const double angle = static_cast<double>(at) / static_cast<double>(nodes.size()) * std::numbers::pi * 2;
		nodes[at].x = kWidth / 2 + std::cos(angle) * kStartX;
		nodes[at].y = kHeight / 2 + std::sin(angle) * kStartY;
		radii.push_back(std::sqrt(nodes[at].half_width * nodes[at].half_width + nodes[at].half_height * nodes[at].half_height));
	}
	std::vector<Force> speeds(nodes.size());
	for (int step = 0; step < kSteps; ++step) {
		std::vector<Force> forces(nodes.size());
		const auto act = [&](std::size_t from, std::size_t to, const Force& force) {
			forces[from].x += force.x;
			forces[from].y += force.y;
			forces[to].x -= force.x;
			forces[to].y -= force.y;
		};
		for (std::size_t i = 0; i < nodes.size(); ++i) {
			forces[i].x += (kWidth / 2 - nodes[i].x) * kCenterPull;
			forces[i].y += (kHeight / 2 - nodes[i].y) * kCenterPull;
			for (std::size_t j = i + 1; j < nodes.size(); ++j) act(i, j, push_between(nodes[i], nodes[j], radii[i], radii[j]));
		}
		for (const WordEdge& edge : graph.edges) {
			const double dx = nodes[edge.to].x - nodes[edge.from].x;
			const double dy = nodes[edge.to].y - nodes[edge.from].y;
			const double distance = std::max(std::sqrt(dx * dx + dy * dy), 0.01);
			const double pull = kSpring * (distance - kSpringLength) * std::min(1.0, edge.weight / kFullSpringWeight);
			act(edge.from, edge.to, { dx / distance * pull, dy / distance * pull });
		}
		for (std::size_t at = 0; at < nodes.size(); ++at) {
			speeds[at].x = (speeds[at].x + forces[at].x) * kDamping;
			speeds[at].y = (speeds[at].y + forces[at].y) * kDamping;
			nodes[at].x += speeds[at].x;
			nodes[at].y += speeds[at].y;
			keep_inside(nodes[at], speeds[at]);
		}
	}
}

}
