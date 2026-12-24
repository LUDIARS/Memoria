// Domain: word-clouds
#include "word_clouds/graph.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "js/coerce.hpp"
#include "js/text.hpp"
#include "word_clouds/store.hpp"

namespace memoria::server::word_clouds {

using portus::Json;

namespace {

constexpr std::size_t kTopWords = 5;
constexpr std::size_t kSummaryUnits = 200;

struct Place {
	double id = 0;
	double depth = 0;
};

//近い順。親を先に、そのあと子を見る
std::vector<Place> places_around(db::Database& db, double id, double radius) {
	std::vector<Place> places = { { id, 0 } };
	std::set<double> seen = { id };
	const auto add = [&](double next, double depth) {
		if (seen.insert(next).second) places.push_back({ next, depth });
	};
	for (std::size_t i = 0; i < places.size(); ++i) {
		const Place here = places[i];
		if (here.depth >= radius) continue;
		if (const std::optional<double> parent = parent_of(db, here.id)) add(*parent, here.depth + 1);
		for (const double child : children_of(db, here.id)) add(child, here.depth + 1);
	}
	return places;
}

double number_or_zero(const Json& value) {
	const double number = js::to_number(value);
	return std::isnan(number) ? 0 : number;
}

//残した語を重い順に 5 つ
std::vector<Json> top_words(const Json& result) {
	std::vector<Json> words;
	for (const Json& word : result.at("words").items()) {
		if (js::truthy(word.at("kept"))) words.push_back(Json::object({ { "word", word.at("word") }, { "weight", word.at("weight") } }));
	}
	std::ranges::stable_sort(words, std::greater<>(), [](const Json& word) { return number_or_zero(word.at("weight")); });
	if (words.size() > kTopWords) words.resize(kTopWords);
	return words;
}

Json describe(db::Database& db, const Place& place, double radius) {
	const Json cloud = find(db, place.id);
	const Json& result = cloud.at("result");
	std::vector<Json> words = top_words(result);
	double total = 0;
	for (const Json& word : words) total += number_or_zero(word.at("weight"));
	const std::string& label = cloud.at("label").as_string();
	//いちばん外側のものだけ、その先に続きがあるかを画面に知らせる
	const std::size_t hidden_children = place.depth == radius ? children_of(db, place.id).size() : 0;
	return Json::object({
		{ "id", place.id }, { "label", label.empty() ? "cloud#" + js::to_string(Json(place.id)) : label },
		{ "parent_cloud_id", cloud.at("parent_cloud_id") }, { "parent_word", cloud.at("parent_word") }, { "origin", cloud.at("origin").as_string() },
		{ "depth", place.depth }, { "total_weight", total }, { "top_words", std::move(words) },
		{ "summary", js::slice_units(result.at("summary").as_string(), kSummaryUnits) }, { "truncated_children", hidden_children },
	});
}

}

Json graph_around(db::Database& db, double id, double radius) {
	const std::vector<Place> places = places_around(db, id, radius);
	Json nodes = Json::array();
	Json edges = Json::array();
	for (const Place& place : places) {
		Json node = describe(db, place, radius);
		const Json& parent = node.at("parent_cloud_id");
		if (!parent.is_null() && std::ranges::find(places, parent.as_number(), &Place::id) != places.end()) {
			edges.push_back(Json::object({ { "from", parent }, { "to", place.id }, { "label", node.at("parent_word").as_string() } }));
		}
		nodes.push_back(std::move(node));
	}
	return Json::object({ { "current", id }, { "radius", radius }, { "nodes", std::move(nodes) }, { "edges", std::move(edges) } });
}

}
