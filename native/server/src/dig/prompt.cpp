// Domain: feed-ingestion
#include "dig/prompt.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include <portus/util.hpp>

namespace memoria::server::dig {

using portus::Json;

namespace {

constexpr std::size_t kShownQueries = 6;
constexpr std::size_t kShownTopics = 16;
constexpr std::size_t kShownSources = 8;

struct Engine {
	std::string_view key;
	std::string_view name;
	std::string_view label;
	std::string_view results_page;		//検索結果のページ。空なら、どこで探すかは LLM に任せる
};

constexpr Engine kEngines[] = {
	{ "default", "default", "デフォルト (claude が自動選択)", "" },
	{ "google", "Google", "Google", "https://www.google.com/search?q=" },
	{ "bing", "Bing", "Bing", "https://www.bing.com/search?q=" },
	{ "duckduckgo", "DuckDuckGo", "DuckDuckGo", "https://duckduckgo.com/?q=" },
	{ "brave", "Brave Search", "Brave Search", "https://search.brave.com/search?q=" },
};

std::string engine_instruction(std::string_view key, const std::string& query) {
	const Engine* engine = std::ranges::find(kEngines, key, &Engine::key);
	if (engine == std::end(kEngines) || engine->results_page.empty()) return "検索エンジンは claude の判断に任せます。";
	return "検索エンジンは " + std::string(engine->name) + " を使ってください。\n"
		"WebFetch は最初に " + std::string(engine->results_page) + portus::percent_encode_component(query) + " を取り、SERP から候補を抽出してから個別ページを取得してください。\n"
		"他の検索エンジンや AI overview ジェネレータは使わないこと。";
}

std::string list_lines(const std::vector<std::string>& items, std::size_t limit) {
	std::string out;
	for (std::size_t i = 0; i < std::min(items.size(), limit); ++i) out += "    - " + items[i] + "\n";
	return out;
}

//前後に空行を 1 つずつ置く
std::string theme_block(const Theme& theme) {
	const ThemeContext& known = theme.context;
	const std::string heading = "\nTHEME: \"" + theme.name + "\"";
	if (known.queries.empty() && known.topics.empty() && known.source_urls.empty()) return heading + " (まだ過去のディグなし — 最初の調査)\n\n";
	std::string out = heading + "\nTHIS IS PART OF AN ONGOING THEME — 既に取得済の文脈は以下:\n";
	if (!known.queries.empty()) out += "  過去のクエリ:\n" + list_lines(known.queries, kShownQueries);
	if (!known.topics.empty()) {
		out += "  既知のキーワード: ";
		for (std::size_t i = 0; i < std::min(known.topics.size(), kShownTopics); ++i) out += (i == 0 ? "" : ", ") + known.topics[i];
		out += "\n";
	}
	if (!known.source_urls.empty()) out += "  既出のソース (重複は避ける):\n" + list_lines(known.source_urls, kShownSources);
	return out + "注意: 既出のキーワード / ソースを単純に再掲しない。 上記文脈と差分を生む新しい視点 / 新しいソースを優先せよ。\n\n";
}

}

Json search_engines() {
	Json out = Json::array();
	for (const Engine& engine : kEngines) out.push_back(Json::object({ { "key", engine.key }, { "name", engine.name }, { "label", engine.label } }));
	return out;
}

std::string preview_prompt(const std::string& query, std::string_view engine) {
	return "You are returning a SERP-style preview as fast as possible.\n" + engine_instruction(engine, query) + R"text(
Use ONLY web search — do NOT fetch or read result pages.
If the search engine displays an AI overview / generative summary, capture it verbatim.

Return STRICTLY one JSON object and nothing else (no prose, no code fences):

{
  "ai_overview": "search engine の AI overview があればその文章 (なければ空文字)",
  "engine": "<used search engine>",
  "results": [
    {
      "title": "...",
      "url": "https://...",
      "snippet": "検索エンジンが返したスニペット 1〜2 文",
      "domain": "..."
    }
  ]
}

- 上位 8〜10 件のみ。
- ai_overview は要約済みの段落 1〜3。なければ "" を返す。
- 各ページの本文を取りにいかないこと (速さが最優先)。

QUERY: )text" + query;
}

std::string research_prompt(const std::string& query, std::string_view engine, const std::optional<Theme>& theme) {
	return "You are a research agent. Use Web search and fetching to gather authoritative sources for the topic the user provides.\n" + engine_instruction(engine, query) + "\n"
		+ (theme ? theme_block(*theme) : "") + R"text(Return STRICTLY one JSON object and nothing else (no prose, no code fences):
{
  "query": "<the original query>",
  "summary": "1〜3 段落で領域を概観 (日本語)",
  "engine": "<used search engine>",
  "sources": [
    {
      "url": "https://...",
      "title": "...",
      "snippet": "1〜2 文で、なぜこのソースが関連するか",
      "topics": ["keyword1", "keyword2", "keyword3"]
    }
  ]
}
- 8〜12 件のソースを返す。
- ドメインや視点が偏らないよう多様性を意識する。
- 各ソースの topics は 2〜4 個。後でグラフ化に使う。
- 重複 URL や無関係な広告ページは除外。
)text" + (theme ? "- THEME 文脈の既出ソースは含めない (上の THEME ブロック参照)。\n" : "") + "QUERY: " + query;
}

}
