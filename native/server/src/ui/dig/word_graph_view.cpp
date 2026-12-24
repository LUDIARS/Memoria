// Domain: web-frontend
#include "ui/dig/word_graph_view.hpp"

#include <algorithm>
#include <cstddef>
#include <vector>

#include "ui/dig/word_graph.hpp"
#include "ui/format.hpp"
#include "ui/words/word_list.hpp"

namespace memoria::server::ui::dig_screen {

using portus::Json;

namespace {

std::string px(double value) {
	return fixed(value, 1);
}

Html edge_line(const WordGraph& graph, const WordEdge& edge, int heaviest) {
	const WordNode& from = graph.nodes[edge.from];
	const WordNode& to = graph.nodes[edge.to];
	const double strength = static_cast<double>(edge.weight) / heaviest;
	return html(R"(<line class="graph-edge" x1="{}" y1="{}" x2="{}" y2="{}" stroke-width="{}" opacity="{}"></line>)",
		px(from.x), px(from.y), px(to.x), px(to.y), px(1 + 2 * strength), fixed(0.18 + 0.6 * strength, 2));
}

Html shape(const WordNode& node) {
	if (!node.is_concrete) return html(R"(<ellipse class="graph-shape" cx="0" cy="0" rx="{}" ry="{}"></ellipse>)", px(node.half_width), px(node.half_height));
	return html(R"(<rect class="graph-shape" x="{}" y="{}" width="{}" height="{}" rx="6" ry="6"></rect>)", px(-node.half_width), px(-node.half_height), px(node.half_width * 2), px(node.half_height * 2));
}

Html label(const WordNode& node) {
	constexpr double kLineHeight = 1.18;
	const double line = node.font_size * kLineHeight;
	double y = -static_cast<double>(node.lines.size()) * line / 2 + line / 2;
	Html lines;
	for (const std::string& text : node.lines) {
		lines += html(R"(<tspan x="0" y="{}">{}</tspan>)", px(y), text);
		y += line;
	}
	return html(R"(<text text-anchor="middle" dominant-baseline="middle" font-size="{}">{}</text>)", px(node.font_size), lines);
}

}

Html word_graph_view(const Json& session, const Json& history, const std::set<std::string>& hidden, const DigPlace& place) {
	std::vector<const Json*> past;
	std::vector<std::string> queries;
	for (const Json& item : history.items()) {
		if (item.at("id") == session.at("id")) continue;
		past.push_back(&item);
		queries.push_back(item.at("query").as_string());
	}
	const WordGraph graph = word_graph(session, queries, hidden);
	if (graph.nodes.empty()) return {};

	int heaviest = 1;
	for (const WordEdge& edge : graph.edges) heaviest = std::max(heaviest, edge.weight);
	Html edges;
	for (const WordEdge& edge : graph.edges) edges += edge_line(graph, edge, heaviest);

	const WordPlace words = { .source = session.at("query").as_string(), .dig_screen = place.address(), .cloud = {} };
	Html nodes;
	std::size_t linked = 0;
	for (const WordNode& node : graph.nodes) {
		const Json* const before = node.past ? past[*node.past] : nullptr;
		linked += before ? 1 : 0;
		const std::string hint = before ? "前のディグ「" + before->at("query").as_string() + "」につながる語。押すとそれを開きます" : std::to_string(node.count) + " 回出てくる語 (" + (node.is_concrete ? "具体" : "抽象") + ")";
		nodes += html(R"(<a class="graph-node {}" href="{}" data-part="{}" transform="translate({},{}) "><title>{}</title>{}{}</a>)",
			before ? "past" : "", Link(before ? place.with_opened(plain(before->at("id"))).address() : word_address(node.word, words)), before ? kPlaceParts : "popup", px(node.x), px(node.y), hint, shape(node), label(node));
	}
	const Html links = linked > 0 ? html(R"(<span class="muted">↪ {} 語が前のディグにつながっています</span>)", linked) : Html();
	return html(R"(<figure class="graph"><figcaption>関連ワードグラフ ({} 語 / {} 本) {}</figcaption><div class="graph-box"><svg viewbox="0 0 720 440" role="group" aria-label="関連ワードグラフ">{}{}</svg></div></figure>)",
		graph.nodes.size(), graph.edges.size(), links, edges, nodes);
}

}
