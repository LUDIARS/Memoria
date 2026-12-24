// Domain: web-frontend
//ディグの画面の、語の関係の図。期待値は、前の画面の digWordCloud (server/public/src/app.ts) を Node で動かして出したもの
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <utility>

#include <portus/json.hpp>

#include "test.hpp"
#include "ui/dig/word_counts.hpp"
#include "ui/dig/word_graph.hpp"

using portus::Json;
using namespace memoria::server::ui::dig_screen;

namespace {

struct Expected {
	const char* word;
	int count;
	bool is_concrete;
	const char* lines;
	double half_width;
	double half_height;
	double x;
	double y;
	int past;		//前の調べものの位置。無ければ -1
};

constexpr std::array kNodes = std::to_array<Expected>({
	{ "WebGPU", 4, true, "WebGPU", 53.250, 20.750, 455.5, 236.8, -1 },
	{ "GPU", 4, true, "↪ GPU", 46.375, 20.750, 559.0, 272.6, 0 },
	{ "compute", 3, false, "compute", 49.388, 18.685, 483.9, 346.8, -1 },
	{ "readback", 3, false, "readbac|k", 49.388, 31.370, 388.2, 406.6, -1 },
	{ "計算シェーダ", 2, false, "計算シェ|ーダ", 44.000, 27.240, 363.1, 297.4, -1 },
	{ "バッファ", 2, true, "バッファ", 48.000, 16.620, 282.1, 368.1, -1 },
	{ "最適化", 2, false, "最適化", 35.000, 16.620, 378.5, 175.1, -1 },
	{ "の計算をブラウザで", 1, false, "の計算をブラ|ウザで", 51.500, 23.110, 181.3, 314.6, -1 },
	{ "staging", 1, false, "staging", 35.913, 14.555, 271.8, 275.7, -1 },
	{ "buffer", 1, false, "buffer", 31.925, 14.555, 226.5, 213.1, -1 },
	{ "v1.0", 1, true, "v1.0", 27.950, 14.555, 321.7, 221.6, -1 },
	{ "を速くする", 1, false, "を速くする", 44.250, 14.555, 188.0, 137.0, -1 },
	{ "を使い回す", 1, false, "を使い回す", 44.250, 14.555, 283.9, 149.8, -1 },
	{ "の落とし穴", 1, false, "の落とし穴", 44.250, 14.555, 257.3, 56.8, -1 },
	{ "アーキテクチャの話", 1, false, "アーキテクチ|ャの話", 51.500, 23.110, 362.1, 77.4, -1 },
	{ "staging-buffer", 1, false, "staging-buf|fer", 51.863, 23.110, 466.5, 25.1, -1 },
	{ "map_async", 1, false, "map_async", 43.888, 14.555, 454.3, 130.3, -1 },
	{ "バッファの同期", 1, false, "バッファの同|期", 51.500, 23.110, 555.4, 161.9, -1 },
});
constexpr std::array kEdges = std::to_array<std::array<int, 3>>({ { 0, 1, 3 }, { 0, 2, 2 }, { 0, 3, 2 }, { 1, 2, 2 }, { 1, 3, 2 }, { 2, 4, 2 }, { 4, 0, 2 }, { 4, 1, 2 }, { 6, 0, 2 }, { 6, 1, 2 } });

Json article(const char* title, const char* snippet, std::initializer_list<const char*> topics) {
	Json names = Json::array();
	for (const char* topic : topics) names.push_back(topic);
	return Json::object({ { "title", title }, { "snippet", snippet }, { "topics", std::move(names) } });
}

Json session() {
	Json sources = Json::array();
	sources.push_back(article("WebGPU の compute shader 入門", "compute shader と readback。GPU の計算をブラウザで", { "WebGPU", "計算シェーダ", "GPU" }));
	sources.push_back(article("readback を速くする", "staging buffer を使い回す readback の設計。WebGPU v1.0", { "バッファ", "GPU", "最適化" }));
	sources.push_back(article("Compute Shader の落とし穴", "機械学習による画像分類の計算を GPU で。アーキテクチャの話", { "計算シェーダ", "WebGPU", "最適化" }));
	sources.push_back(article("staging-buffer と map_async", "バッファの同期。a_very_long_identifier_name_over_limit も出る", { "バッファ", "同期" }));
	return Json::object({ { "query", "shader の計算" }, { "result", Json::object({ { "sources", std::move(sources) } }) } });
}

bool near(double a, double b, double margin) {
	return std::abs(a - b) <= margin;
}

}

TEST(ui_dig_graph, "画面: 語の関係の図は、前の画面と同じ語・線・並びになる") {
	const WordGraph graph = word_graph(session(), { "GPU の同期について", "バッファと同期" }, {});
	CHECK(graph.nodes.size() == kNodes.size());
	for (std::size_t at = 0; at < std::min(graph.nodes.size(), kNodes.size()); ++at) {
		const WordNode& node = graph.nodes[at];
		const Expected& wanted = kNodes[at];
		std::string lines;
		for (const std::string& line : node.lines) lines += (lines.empty() ? "" : "|") + line;
		CHECK(node.word == wanted.word && node.count == wanted.count && node.is_concrete == wanted.is_concrete && lines == wanted.lines);
		CHECK(near(node.half_width, wanted.half_width, 0.01) && near(node.half_height, wanted.half_height, 0.01));
		CHECK(near(node.x, wanted.x, 0.5) && near(node.y, wanted.y, 0.5));
		CHECK((node.past ? static_cast<int>(*node.past) : -1) == wanted.past);
	}
	CHECK(graph.edges.size() == kEdges.size());
	for (std::size_t at = 0; at < std::min(graph.edges.size(), kEdges.size()); ++at) {
		const WordEdge& edge = graph.edges[at];
		CHECK(static_cast<int>(edge.from) == kEdges[at][0] && static_cast<int>(edge.to) == kEdges[at][1] && edge.weight == kEdges[at][2]);
	}
}

TEST(ui_dig_graph_hidden, "画面: 今後出さない語は、図にも出さない。語が無ければ、図も無い") {
	const WordGraph graph = word_graph(session(), {}, { "webgpu" });
	for (const WordNode& node : graph.nodes) CHECK(node.key != "webgpu");
	CHECK(word_graph(Json::object({ { "query", "x" } }), {}, {}).nodes.empty());
}

TEST(ui_dig_words, "画面: 長すぎる並びと、ありふれた語は数えない。書き方は初めのもの") {
	const WordCounts counts = count_words("The WebGPU webgpu ab a--b これはとてもながいひらがなのならび 記事 GPU 😀 言語");
	CHECK(counts.items().size() == 4);
	CHECK(counts.items().at(0).word == "WebGPU" && counts.items().at(0).count == 2);
	CHECK(counts.items().at(1).key == "a--b" && counts.items().at(2).key == "gpu" && counts.items().at(3).key == "言語");
	CHECK(looks_concrete("GPU") && looks_concrete("Vulkan") && looks_concrete("v2") && looks_concrete("バッファ") && !looks_concrete("アーキテクチャ") && !looks_concrete("shader") && !looks_concrete("設計"));
}
