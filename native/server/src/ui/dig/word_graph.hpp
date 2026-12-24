// Domain: web-frontend
#pragma once
//調べた記事に出てくる語の関係の図: よく出る語を丸と四角、同じ記事に出る 2 語を線で結ぶ。
//中身は前の画面の digWordCloud (server/public/src/app.ts) と同じ。並べるのもここで済ませるので、画面に JS は要らない
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <portus/json.hpp>

namespace memoria::server::ui::dig_screen {

struct WordNode {
	std::string key;						//小文字にそろえた語
	std::string word;						//見せる書き方 (初めに出てきたもの)
	int count = 0;
	bool is_concrete = false;				//製品名や版のような、具体的なもの (四角で描く)
	std::optional<std::size_t> past;		//同じ語を含む、前の調べものの位置
	std::vector<std::string> lines;			//図の中の文字。長い語は 2 行に折る
	double font_size = 0;
	double half_width = 0;
	double half_height = 0;
	double x = 0;							//まん中
	double y = 0;
};

struct WordEdge {
	std::size_t from = 0;		//nodes の位置
	std::size_t to = 0;
	int weight = 0;				//両方の語が出てくる記事の数
};

struct WordGraph {
	static constexpr double kWidth = 720;
	static constexpr double kHeight = 440;

	std::vector<WordNode> nodes;
	std::vector<WordEdge> edges;
};

//session は API の 1 件。past_queries は、ほかの調べものの問い (新しい順)。hidden は出さない語 (小文字)
[[nodiscard]] WordGraph word_graph(const portus::Json& session, const std::vector<std::string>& past_queries, const std::set<std::string>& hidden);

}
