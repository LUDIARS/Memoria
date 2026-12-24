// Domain: web-frontend
#include "ui/dig/cloud_tree_view.hpp"

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ui/format.hpp"

namespace memoria::server::ui::dig_screen {

using portus::Json;

namespace {

constexpr std::size_t kShownWords = 3;

std::string top_words(const Json& node) {
	std::string words;
	std::size_t count = 0;
	for (const Json& item : node.at("top_words").items()) {
		if (count++ < kShownWords) words += (words.empty() ? "" : " / ") + plain(item.at("word"));
	}
	return words;
}

class Tree {
public:
	Tree(const Json& graph, const DigPlace& place) : graph_(graph), place_(place) {
		for (const Json& node : graph.at("nodes").items()) nodes_.emplace(node.at("id").as_number(), &node);
		for (const Json& edge : graph.at("edges").items()) {
			children_[edge.at("from").as_number()].push_back(edge.at("to").as_number());
			has_parent_.insert(edge.at("to").as_number());
		}
	}

	//親が図の中に無いものから、下へ
	[[nodiscard]] Html draw() {
		Html roots;
		for (const Json& node : graph_.at("nodes").items()) {
			if (const double id = node.at("id").as_number(); !has_parent_.contains(id)) roots += branch(id);
		}
		return roots;
	}

private:
	Html branch(double id) {
		if (!drawn_.insert(id).second) return {};
		const Json& node = *nodes_.at(id);
		Html below;
		for (const double child : children_[id]) below += branch(child);
		if (const double hidden = node.at("truncated_children").as_number(); hidden > 0) below += html(R"(<li class="muted">この先に、あと {} つ</li>)", grouped(hidden));
		const bool is_current = node.at("id") == graph_.at("current");
		const std::string& from_word = node.at("parent_word").as_string();
		const Html origin = node.at("origin") == Json("merged") ? html(R"(<span class="from">まとめた雲</span>)") : from_word.empty() || !has_parent_.contains(id) ? Html() : html(R"(<span class="from">{} →</span>)", from_word);
		return html(R"(<li>{} <a class="{}" href="{}" data-part="{}" title="{}">{}</a> <span class="muted">{}</span>{}</li>)",
			origin, is_current ? "current" : "", Link(place_.with_cloud(plain(node.at("id"))).address()), kPlaceParts, node.at("summary").as_string(), node.at("label").as_string(), top_words(node),
			below.empty() ? Html() : html(R"(<ul>{}</ul>)", below));
	}

	const Json& graph_;
	const DigPlace& place_;
	std::map<double, const Json*> nodes_;
	std::map<double, std::vector<double>> children_;
	std::set<double> has_parent_;
	std::set<double> drawn_;
};

}

Html cloud_tree_view(const Json& graph, const DigPlace& place) {
	if (graph.at("nodes").items().size() < 2) return {};
	return html(R"(<ul class="cloud-tree">{}</ul>)", Tree(graph, place).draw());
}

}
