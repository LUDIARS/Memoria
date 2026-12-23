#include "ui/dig/cloud_graph_view.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <numbers>
#include <string>
#include <vector>

#include "js/text.hpp"
#include "ui/format.hpp"

namespace memoria::server::ui::dig_screen {

using portus::Json;

namespace {

constexpr double kCenterX = 380;
constexpr double kCenterY = 230;
constexpr std::array kRings = { 0.0, 110.0, 200.0, 280.0 };		//まん中からの距離
constexpr double kRingTurn = 0.18;								//輪ごとに少し回して、線が重ならないようにする
constexpr double kSmallest = 14;
constexpr double kSizeRange = 14;
constexpr double kCurrentSize = 26;
constexpr std::size_t kLabelUnits = 18;
constexpr std::size_t kEdgeLabelUnits = 14;
constexpr std::size_t kShownWords = 3;

struct Spot {
	double x = 0;
	double y = 0;
};

std::string px(double value) {
	return fixed(value, 1);
}

std::map<double, Spot> spots_of(const Json& nodes) {
	std::array<std::vector<double>, kRings.size()> rings;
	for (const Json& node : nodes.items()) {
		const double depth = node.at("depth").as_number();
		if (depth >= 0 && depth < static_cast<double>(rings.size())) rings[static_cast<std::size_t>(depth)].push_back(node.at("id").as_number());
	}
	std::map<double, Spot> spots;
	for (std::size_t depth = 0; depth < rings.size(); ++depth) {
		const std::vector<double>& ids = rings[depth];
		for (std::size_t at = 0; at < ids.size(); ++at) {
			const double angle = static_cast<double>(at) / static_cast<double>(ids.size()) * std::numbers::pi * 2 - std::numbers::pi / 2 + static_cast<double>(depth) * kRingTurn;
			spots[ids[at]] = { kCenterX + std::cos(angle) * kRings[depth], kCenterY + std::sin(angle) * kRings[depth] };
		}
	}
	return spots;
}

Html edge_line(const Json& edge, const std::map<double, Spot>& spots) {
	const auto from = spots.find(edge.at("from").as_number());
	const auto to = spots.find(edge.at("to").as_number());
	if (from == spots.end() || to == spots.end()) return {};
	const Spot& a = from->second;
	const Spot& b = to->second;
	return html(R"(<line class="graph-edge" x1="{}" y1="{}" x2="{}" y2="{}"></line><text class="graph-note" x="{}" y="{}" text-anchor="middle">{}</text>)",
		px(a.x), px(a.y), px(b.x), px(b.y), px((a.x + b.x) / 2), px((a.y + b.y) / 2 - 4), js::slice_units(edge.at("label").as_string(), kEdgeLabelUnits));
}

struct Words {
	std::string shown;		//図の中に出す、上の 3 つ
	std::string all;		//重みも付けた、乗せたときに出る分
};

Words words_of(const Json& node) {
	Words out;
	std::size_t count = 0;
	for (const Json& item : node.at("top_words").items()) {
		const std::string word = plain(item.at("word"));
		if (count++ < kShownWords) out.shown += (out.shown.empty() ? "" : " / ") + word;
		out.all += (out.all.empty() ? "" : ", ") + word + " (" + plain(item.at("weight")) + ")";
	}
	return out;
}

}

Html cloud_graph_view(const Json& graph, const DigPlace& place) {
	const Json& nodes = graph.at("nodes");
	if (nodes.items().size() < 2) return {};
	const std::map<double, Spot> spots = spots_of(nodes);
	double heaviest = 1;
	for (const Json& node : nodes.items()) heaviest = std::max(heaviest, node.at("total_weight").as_number());

	Html edges;
	for (const Json& edge : graph.at("edges").items()) edges += edge_line(edge, spots);
	Html drawn;
	for (const Json& node : nodes.items()) {
		const auto found = spots.find(node.at("id").as_number());
		if (found == spots.end()) continue;
		const Spot& spot = found->second;
		const bool is_current = node.at("id") == graph.at("current");
		const double weight = node.at("total_weight").as_number();
		const double radius = (is_current ? kCurrentSize : kSmallest) + (weight > 0 ? weight : 1) / heaviest * kSizeRange;
		const Words words = words_of(node);
		const std::string& label = node.at("label").as_string();
		const double hidden_children = node.at("truncated_children").as_number();
		const Html more = hidden_children > 0 ? html(R"(<text class="graph-note" y="{}" text-anchor="middle">…+{}</text>)", px(radius + 14), plain(node.at("truncated_children"))) : Html();
		drawn += html(R"(<a class="graph-node {}" href="{}" data-part="{}" transform="translate({},{}) "><title>{}
{}
{}</title><circle class="graph-shape" r="{}"></circle><text class="graph-name" y="{}" text-anchor="middle">{}</text><text class="graph-note" y="4" text-anchor="middle">{}</text>{}</a>)",
			is_current ? "current" : "", Link(place.with_cloud(plain(node.at("id"))).address()), kPlaceParts, px(spot.x), px(spot.y), label, node.at("summary").as_string(), words.all, px(radius), px(-radius - 6), js::slice_units(label, kLabelUnits), words.shown, more);
	}
	return html(R"(<figure class="graph"><div class="graph-box"><svg viewbox="0 0 760 460" role="group" aria-label="雲のつながり">{}{}</svg></div><figcaption class="muted">丸を押すと、その雲に切り替わります。3 つ先まで出ます (その先の数は「…+N」)</figcaption></figure>)", edges, drawn);
}

}
