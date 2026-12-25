// Domain: ai-hub
#include "ai_hub/writer.hpp"

#include <cstddef>
#include <exception>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include <portus/text.hpp>

#include "ai_hub/reply_text.hpp"
#include "ai_hub/tags.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

constexpr std::size_t kTaggedBodyUnits = 4000;

const chains::Part kWrite{ .name = "write", .failure = "llm-failed" };
const chains::Part kTags{ .name = "tags", .is_required = false, .failure = "llm-failed", .after = "write" };

constexpr const char* kStyle = R"text(読者は企業の現役エンジニア。専門用語は噛み砕かずそのまま使ってよい (初学者向けの過度な平易化はしない)。与えられた作業内容(source)の事実を実例の起点にし、設計判断の背景・トレードオフ・代替案・落とし穴まで踏み込んで技術的に深く解釈する (長くなってよい)。断定的でややトゲのある (挑発的な) 文体は残すが、初学者向けの砕けた口調 (「〜だぜ」「〜じゃね?」調) は使わない。AI は道具・判断は人間、という視点は保つ。タイトルはカッコ無しのパンチ重視。Markdown の見出し (#, ##)・箇条書き・必要なら ```コードブロック``` を使う。Notion 独自記法は使わない。誇張や捏造をせず、source の事実だけを基に書く。)text";

//`${value}`。項目が無ければ undefined
std::string shown_field(const Json& item, std::string_view key) {
	(void)js::property(item, key);		//null なら失敗にする
	const Json* const value = item.find(key);
	return value ? js::to_string(*value) : "undefined";
}

std::string source_lines(const Json& sources) {
	std::string out;
	for (const Json& source : sources.items()) {
		const std::string kind = shown_field(source, "kind");
		const Json& repo = source.at("repo");
		out += (out.empty() ? "- " : "\n- ") + kind + (js::truthy(repo) ? " (" + js::to_string(repo) + ")" : "") + ": " + shown_field(source, "ref");
	}
	return out.empty() ? "(出所参照なし — 与えられた要約とアングルの範囲で書く)" : out;
}

std::string article_prompt(const Topic& topic) {
	return "あなたはゲーム開発の技術記事ライターだ。 以下のトピックを 1 本の技術記事にする。\n"
		"\n"
		"## 文体スタイル (厳守)\n" + std::string(kStyle) + "\n"
		"\n"
		"## トピック\n"
		"タイトル案: " + topic.title + "\n"
		"要約 (なぜ記事になるか): " + topic.summary + "\n"
		"提案アングル: " + topic.angle + "\n"
		"\n"
		"## 出所 (この事実だけを根拠にする。 捏造禁止)\n" + source_lines(topic.source_refs) + R"text(

## 出力形式 (厳守)
記事本文だけをプレーンな Markdown で出力する。 JSON にしない。 前後に説明文を付けない。
1 行目を `# 記事タイトル` (H1) にし、 2 行目以降に本文を書く。
本文中のコード例は ```言語 ... ``` のコードブロックで書いてよい (出力全体を ``` で包まない)。)text";
}

std::string tags_prompt(const std::string& title, const std::string& body) {
	return R"text(あなたは技術記事に分類タグを付ける司書だ。 以下の記事に 5 分類でタグを付けよ。
各分類は 0〜3 個。 該当が無ければその分類は省略してよい。 記事に明示された事実のみ (推測で増やさない)。
- 言語: プログラミング言語 (TypeScript / C++ / Rust / Python 等)
- プロジェクト: 対象リポ・サービス名 (Memoria / Ergo / Pictor 等)
- 内容タイプ: 作業の性質 (設計 / 開発 / 運用 / テスト / デバッグ / リファクタ / 調査 等)
- 技術領域: 扱った領域 (ネットワーク / 描画 / DB / AI / ビルド / UI / 認証 / 並行処理 等)
- その他: 上記に入らない特徴語

## タイトル
)text" + title + "\n## 本文 (先頭のみ)\n" + js::slice_units(body, kTaggedBodyUnits) + R"text(

## 出力形式
次の JSON 配列だけを返せ (前後に説明を付けない):
[{ "category": "言語", "value": "TypeScript" }, { "category": "技術領域", "value": "ネットワーク" }])text";
}

//出所のリポジトリの名前は、LLM に頼らずにタグにする
Json project_tags(const Json& sources) {
	Json tags = Json::array();
	for (const Json& source : sources.items()) {
		const std::string_view repo = portus::ecma_trim(source.at("repo").as_string());
		if (!repo.empty()) tags.push_back(make_tag(kProjectCategory, std::string(repo)));
	}
	return tags;
}

}

void Writer::plan(chains::Step& step) {
	step.plan(kWrite);
	step.plan(kTags);
}

WrittenArticle Writer::write(const Topic& topic, chains::Step& step) const {
	ArticleText article = step.run(kWrite, [&](chains::Step& unit) {
		ArticleText out = split_article(llm_.run({ .task = llm::Task::article_write, .prompt = article_prompt(topic), .tools = {}, .stop = unit.stop() }), topic.title);
		if (out.body.empty()) throw std::runtime_error("LLM が本文を返しませんでした");
		unit.result(Json::object({ { "title", out.title }, { "chars", portus::utf16_length(out.body) } }));
		return out;
	});
	Json suggested = Json::array();
	const std::optional<std::string> problem = step.attempt(kTags, [&](chains::Step& unit) {
		suggested = suggest_tags(article.title, article.body, unit.stop());
		unit.result(Json::object({ { "count", suggested.items().size() } }));
	});
	if (problem) log_.warn("[ai-hub] could not tag an article: " + *problem);
	Json tags = merged_tags(project_tags(topic.source_refs), suggested);
	return { std::move(article.title), std::move(article.body), std::move(tags) };
}

Json Writer::suggest_tags(const std::string& title, const std::string& body, const runtime::StopFlag& stop) const {
	return suggested_tags(first_json_array(llm_.run({ .task = llm::Task::article_tags, .prompt = tags_prompt(title, body), .tools = {}, .stop = stop })));
}

}
