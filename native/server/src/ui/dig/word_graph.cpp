// Domain: web-frontend
#include "ui/dig/word_graph.hpp"

#include <algorithm>
#include <functional>
#include <unordered_map>
#include <utility>

#include "js/coerce.hpp"
#include "ui/dig/graph_layout.hpp"
#include "ui/dig/word_counts.hpp"

namespace memoria::server::ui::dig_screen {

using portus::Json;

namespace {

constexpr std::size_t kMaxNodes = 30;
constexpr std::size_t kPartners = 3;		//1 語から引く線。多いと、図が毛玉になる
constexpr int kMinSharedArticles = 2;
constexpr int kMinCount = 2;
constexpr std::size_t kLongEnough = 4;		//1 度しか出なくても、語とみなす長さ

std::string article_text(const Json& source) {
	std::string topics;
	for (const Json& topic : source.at("topics").items()) topics += (topics.empty() ? "" : " ") + js::to_string(topic);
	return source.at("title").as_string() + " " + source.at("snippet").as_string() + " " + topics;
}

//よく出る順に 30 語。調べた言葉そのものは、出ていて当たり前なので除く
std::vector<WordNode> frequent_words(const std::vector<WordCounts>& articles, const WordCounts& asked, const std::set<std::string>& hidden) {
	WordCounts all;
	for (const WordCounts& article : articles) {
		for (const WordCounts::Item& item : article.items()) all.add(item.key, item.word, item.count);
	}
	std::vector<WordNode> nodes;
	for (const WordCounts::Item& item : all.items()) {
		if (asked.contains(item.key) || hidden.contains(item.key)) continue;
		//かなと漢字は 1 文字 3 バイト
		const std::size_t length = has_japanese(item.key) ? item.key.size() / 3 : item.key.size();
		if (item.count < kMinCount && length < kLongEnough) continue;
		WordNode node;
		node.key = item.key;
		node.word = item.word;
		node.count = item.count;
		node.is_concrete = looks_concrete(item.word);
		nodes.push_back(std::move(node));
	}
	std::ranges::stable_sort(nodes, std::greater<>(), &WordNode::count);
	if (nodes.size() > kMaxNodes) nodes.erase(nodes.begin() + static_cast<std::ptrdiff_t>(kMaxNodes), nodes.end());
	return nodes;
}

using Pair = std::pair<std::size_t, std::size_t>;

struct PairHash {
	std::size_t operator()(const Pair& pair) const { return pair.first * kMaxNodes + pair.second; }
};

//同じ記事に出る 2 語と、その記事の数。初めに出てきた順
std::vector<WordEdge> shared_articles(const std::vector<WordCounts>& articles, const std::vector<WordNode>& nodes) {
	std::unordered_map<std::string, std::size_t> places;
	for (std::size_t at = 0; at < nodes.size(); ++at) places.emplace(nodes[at].key, at);
	std::vector<WordEdge> pairs;
	std::unordered_map<Pair, std::size_t, PairHash> known;
	for (const WordCounts& article : articles) {
		std::vector<std::size_t> present;
		for (const WordCounts::Item& item : article.items()) {
			if (const auto found = places.find(item.key); found != places.end()) present.push_back(found->second);
		}
		for (std::size_t i = 0; i < present.size(); ++i) {
			for (std::size_t j = i + 1; j < present.size(); ++j) {
				const bool in_order = nodes[present[i]].key < nodes[present[j]].key;
				const Pair pair = in_order ? Pair(present[i], present[j]) : Pair(present[j], present[i]);
				const auto [found, added] = known.try_emplace(pair, pairs.size());
				if (added) pairs.push_back({ pair.first, pair.second, 0 });
				pairs[found->second].weight += 1;
			}
		}
	}
	return pairs;
}

//1 語につき、結びつきの強い 3 本まで
std::vector<WordEdge> strongest(const std::vector<WordEdge>& pairs, std::size_t node_count) {
	std::vector<std::vector<WordEdge>> partners(node_count);
	for (const WordEdge& pair : pairs) {
		if (pair.weight < kMinSharedArticles) continue;
		partners[pair.from].push_back({ pair.from, pair.to, pair.weight });
		partners[pair.to].push_back({ pair.to, pair.from, pair.weight });
	}
	std::vector<WordEdge> edges;
	std::set<Pair> drawn;
	for (std::vector<WordEdge>& picks : partners) {
		std::ranges::stable_sort(picks, std::greater<>(), &WordEdge::weight);
		for (std::size_t at = 0; at < std::min(picks.size(), kPartners); ++at) {
			if (drawn.insert(std::minmax(picks[at].from, picks[at].to)).second) edges.push_back(picks[at]);
		}
	}
	return edges;
}

void mark_past(std::vector<WordNode>& nodes, const std::vector<std::string>& past_queries) {
	for (std::size_t at = 0; at < past_queries.size(); ++at) {
		const WordCounts words = count_words(past_queries[at]);
		for (WordNode& node : nodes) {
			if (!node.past && words.contains(node.key)) node.past = at;
		}
	}
}

}

WordGraph word_graph(const Json& session, const std::vector<std::string>& past_queries, const std::set<std::string>& hidden) {
	std::vector<WordCounts> articles;
	for (const Json& source : session.at("result").at("sources").items()) articles.push_back(count_words(article_text(source)));
	WordGraph graph;
	graph.nodes = frequent_words(articles, count_words(session.at("query").as_string()), hidden);
	if (graph.nodes.empty()) return graph;
	graph.edges = strongest(shared_articles(articles, graph.nodes), graph.nodes.size());
	mark_past(graph.nodes, past_queries);
	fit_labels(graph.nodes);
	arrange(graph);
	return graph;
}

}
