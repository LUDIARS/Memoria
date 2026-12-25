// Domain: ai-hub
#include "ai_hub/digest.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "ai_hub/articles.hpp"
#include "ai_hub/day_material.hpp"
#include "ai_hub/reply_text.hpp"
#include "ai_hub/seeds.hpp"
#include "js/coerce.hpp"
#include "settings/store.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

std::size_t max_articles(db::Database& db) {
	constexpr double kDefault = 3;
	constexpr double kMost = 10;
	const double written = settings::load(db).number("ai_digest.max_articles", kDefault);
	return static_cast<std::size_t>(std::isfinite(written) && written > 0 ? std::min(kMost, std::floor(written)) : kDefault);
}

std::string topics_prompt(const std::string& material) {
	return R"text(あなたはゲーム開発者の作業ログから「技術記事のネタ」 を見つける編集者だ。
以下の作業ログを読み、 技術記事になりうるトピックを重要度の高い順に最大 8 件抽出せよ。
記事性 (他者にとっての学び・面白さ) が高いものを上位にする。 些末な雑務は除外する。

## 作業ログ
)text" + material + R"text(

## 出力形式
次の JSON 配列だけを返せ (前後に説明を付けない)。 重要度の高い順:
[{ "title": "...", "summary": "なぜ記事になるか", "angle": "提案アングル", "topicKey": "repo:theme 等の重複排除キー", "sourceRefs": [{ "kind": "git_commit", "ref": "...", "repo": "..." }] }])text";
}

Json read_sources(const Json& written) {
	Json out = Json::array();
	for (const Json& one : written.items()) {
		const std::string& kind = one.at("kind").as_string();
		const std::string& ref = one.at("ref").as_string();
		if (kind.empty() && ref.empty()) continue;
		const Json& repo = one.at("repo");
		out.push_back(Json::object({ { "kind", kind }, { "ref", ref }, { "repo", repo.is_string() ? repo : Json() } }));
	}
	return out;
}

std::vector<Topic> read_topics(const std::string& reply) {
	std::vector<Topic> topics;
	const std::optional<Json> written = find_json_array(reply);
	if (!written) throw std::runtime_error("LLM の返事から、題材の一覧を読めませんでした");		//題材の無い日 (空の配列) とは分ける
	for (const Json& one : written->items()) {
		if (!one.at("title").is_string() || js::trimmed(one.at("title")).empty()) continue;
		topics.push_back({
			.title = js::trimmed(one.at("title")), .summary = one.at("summary").as_string(), .angle = one.at("angle").as_string(), .key = one.at("topicKey").as_string(),
			.source_refs = read_sources(one.at("sourceRefs")),
		});
	}
	return topics;
}

Json write_article(const DigestDeps& deps, const Topic& topic, const std::string& date) {
	const WrittenArticle written = deps.writer.write(topic);
	return deps.database.with([&](db::Database& db) {
		const std::int64_t id = add_article(db, {
			.title = written.title, .body = written.body, .topic_key = topic.key.empty() ? std::nullopt : std::optional(topic.key), .source_refs = topic.source_refs, .origin = "digest",
			.for_date = date, .tags = written.tags,
		});
		return find_article(db, static_cast<double>(id));
	});
}

Json keep_as_seed(const DigestDeps& deps, const Topic& topic, const std::string& date) {
	return deps.database.with([&](db::Database& db) {
		const std::int64_t id = add_seed(db, { .title = topic.title, .summary = topic.summary, .angle = topic.angle, .source_refs = topic.source_refs, .for_date = date });
		return find_seed(db, static_cast<double>(id));
	});
}

}

Json make_digest(const DigestDeps& deps, const std::string& date) {
	const std::string prompt = topics_prompt(day_material(deps.database, deps.env, date));
	const std::vector<Topic> topics = read_topics(deps.llm.run({ .task = llm::Task::article_topics, .prompt = prompt, .tools = std::nullopt }));
	const std::size_t limit = std::min(topics.size(), deps.database.with(max_articles));

	Json articles = Json::array();
	std::vector<const Topic*> left;
	for (std::size_t i = limit; i < topics.size(); ++i) left.push_back(&topics[i]);
	for (std::size_t i = 0; i < limit; ++i) {
		try {
			articles.push_back(write_article(deps, topics[i], date));
		} catch (const std::exception& error) {
			deps.log.warn(std::string("[ai-hub] could not write an article, keeping it as a seed: ") + error.what());
			left.push_back(&topics[i]);
		}
	}
	Json seeds = Json::array();
	for (const Topic* const topic : left) seeds.push_back(keep_as_seed(deps, *topic, date));
	deps.log.info("[ai-hub] digest of " + date + ": topics=" + std::to_string(topics.size()) + " articles=" + std::to_string(articles.items().size()) + " seeds=" + std::to_string(seeds.items().size()));
	return Json::object({ { "articles", std::move(articles) }, { "seeds", std::move(seeds) } });
}

Json write_seed(const DigestDeps& deps, const Json& seed) {
	const Json& sources = seed.at("source_refs");
	const WrittenArticle written = deps.writer.write({ .title = seed.at("title").as_string(), .summary = seed.at("summary").as_string(), .angle = seed.at("angle").as_string(), .key = {}, .source_refs = sources });
	return deps.database.with([&](db::Database& db) {
		const std::int64_t id = add_article(db, {
			.title = written.title, .body = written.body, .topic_key = std::nullopt, .source_refs = sources, .origin = "requested", .for_date = js::string_only(seed.at("for_date")), .tags = written.tags,
		});
		return find_article(db, static_cast<double>(id));
	});
}

}
