// Domain: ai-hub
#include "ai_hub/digest.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <future>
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

const chains::Part kMaterial{ .name = "material", .failure = "storage-failed" };
const chains::Part kTopics{ .name = "topics", .failure = "llm-failed", .after = "material" };
const chains::Part kArticles{ .name = "articles", .after = "topics", .effect = portus::UnitEffect::committed };
const chains::Part kSeeds{ .name = "seeds", .failure = "storage-failed", .after = "articles", .effect = portus::UnitEffect::committed };
const chains::Part kSave{ .name = "save", .failure = "storage-failed", .after = "tags", .effect = portus::UnitEffect::committed };

chains::Part article_part(std::size_t index) {
	return { .name = "article", .key = std::to_string(index + 1), .is_required = false, .effect = portus::UnitEffect::committed };
}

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

Json write_article(const DigestDeps& deps, const Topic& topic, const std::string& date, chains::Step& step) {
	Writer::plan(step);
	const WrittenArticle written = deps.writer.write(topic, step);
	Json article = deps.database.with([&](db::Database& db) {
		const std::int64_t id = add_article(db, {
			.title = written.title, .body = written.body, .topic_key = topic.key.empty() ? std::nullopt : std::optional(topic.key), .source_refs = topic.source_refs, .origin = "digest",
			.for_date = date, .tags = written.tags,
		});
		return find_article(db, static_cast<double>(id));
	});
	step.result(Json::object({ { "articleId", article.at("id") } }));
	return article;
}

//題材ごとに 1 本。書けなかった所は null
std::vector<Json> write_articles(const DigestDeps& deps, const std::vector<Topic>& topics, std::size_t count, const std::string& date, std::launch policy, chains::Step& step) {
	std::vector<Json> out(count);
	std::vector<std::future<void>> writing;
	for (std::size_t i = 0; i < count; ++i) step.plan(article_part(i));
	for (std::size_t i = 0; i < count; ++i) {
		writing.push_back(std::async(policy, [&, i] {
			const std::optional<std::string> problem = step.attempt(article_part(i), [&](chains::Step& unit) { out[i] = write_article(deps, topics[i], date, unit); });
			if (problem) deps.log.warn("[ai-hub] could not write an article, keeping it as a seed: " + *problem);
		}));
	}
	for (std::future<void>& one : writing) one.get();
	return out;
}

Json keep_as_seeds(const DigestDeps& deps, const std::vector<const Topic*>& topics, const std::string& date) {
	return deps.database.with([&](db::Database& db) {
		lapilli::sqlite::Transaction transaction(db);
		Json seeds = Json::array();
		for (const Topic* const topic : topics) {
			const std::int64_t id = add_seed(db, { .title = topic->title, .summary = topic->summary, .angle = topic->angle, .source_refs = topic->source_refs, .for_date = date });
			seeds.push_back(find_seed(db, static_cast<double>(id)));
		}
		transaction.commit();
		return seeds;
	});
}

//articles と、ネタに回す題材 (書かなかったものの後に、書けなかったもの)
struct Written {
	Json articles = Json::array();
	std::vector<const Topic*> left;
};

Json digest(const DigestDeps& deps, const std::string& date, std::launch policy, chains::Step& step) {
	for (const chains::Part* const part : { &kMaterial, &kTopics, &kArticles, &kSeeds }) step.plan(*part);
	const std::string material = step.run(kMaterial, [&](chains::Step& unit) {
		DayMaterial day = day_material(deps.database, deps.env, date);
		unit.result(Json::object({ { "events", day.events }, { "hasSessionLog", day.has_session_log } }));
		return std::move(day.text);
	});
	const std::vector<Topic> topics = step.run(kTopics, [&](chains::Step& unit) {
		std::vector<Topic> out = read_topics(deps.llm.run({ .task = llm::Task::article_topics, .prompt = topics_prompt(material), .tools = {}, .stop = unit.stop() }));
		unit.result(Json::object({ { "count", out.size() } }));
		return out;
	});
	Written written = step.run(kArticles, [&](chains::Step& unit) {
		Written out;
		const std::size_t limit = std::min(topics.size(), deps.database.with(max_articles));
		for (std::size_t i = limit; i < topics.size(); ++i) out.left.push_back(&topics[i]);
		std::vector<Json> articles = write_articles(deps, topics, limit, date, policy, unit);
		for (std::size_t i = 0; i < limit; ++i) {
			if (articles[i].is_null()) out.left.push_back(&topics[i]);
			else out.articles.push_back(std::move(articles[i]));
		}
		unit.result(Json::object({ { "written", out.articles.items().size() } }));
		return out;
	});
	Json seeds = step.run(kSeeds, [&](chains::Step& unit) {
		Json out = keep_as_seeds(deps, written.left, date);
		unit.result(Json::object({ { "count", out.items().size() } }));
		return out;
	});
	deps.log.info("[ai-hub] digest of " + date + ": topics=" + std::to_string(topics.size()) + " articles=" + std::to_string(written.articles.items().size()) + " seeds=" + std::to_string(seeds.items().size()));
	return Json::object({ { "articles", std::move(written.articles) }, { "seeds", std::move(seeds) } });
}

Json without_bodies(Json made) {
	Json articles = Json::array();
	for (const Json& article : made.at("articles").items()) {
		Json shown = Json::object({});
		for (const auto& [key, value] : article.members()) {
			if (key != "body_md") shown.set(key, value);
		}
		articles.push_back(std::move(shown));
	}
	made.set("articles", std::move(articles));
	return made;
}

Json seed_article(const DigestDeps& deps, const Json& seed, chains::Step& step) {
	Writer::plan(step);
	step.plan(kSave);
	const Json& sources = seed.at("source_refs");
	const WrittenArticle written = deps.writer.write({ .title = seed.at("title").as_string(), .summary = seed.at("summary").as_string(), .angle = seed.at("angle").as_string(), .key = {}, .source_refs = sources }, step);
	return step.run(kSave, [&](chains::Step& unit) {
		Json article = deps.database.with([&](db::Database& db) {
			lapilli::sqlite::Transaction transaction(db);
			const std::int64_t id = add_article(db, {
				.title = written.title, .body = written.body, .topic_key = std::nullopt, .source_refs = sources, .origin = "requested", .for_date = js::string_only(seed.at("for_date")), .tags = written.tags,
			});
			finish_seed(db, seed.at("id").as_number(), id);
			transaction.commit();
			return find_article(db, static_cast<double>(id));
		});
		unit.result(Json::object({ { "articleId", article.at("id") } }));
		return article;
	});
}

}

Json make_digest(const DigestDeps& deps, const std::string& date) {
	return deps.chains.run_here(kDigestLane, date, [&](chains::Step& step) { return digest(deps, date, std::launch::deferred, step); });
}

void start_digest(const DigestDeps& deps, const std::string& date, const chains::WorkPtr& work) {
	deps.chains.run_in_background(work, [deps, date](chains::Step& step) { return without_bodies(digest(deps, date, std::launch::async, step)); });
}

Json write_seed(const DigestDeps& deps, const Json& seed) {
	return deps.chains.run_here(kSeedLane, js::to_string(seed.at("id")), [&](chains::Step& step) { return seed_article(deps, seed, step); });
}

void start_seed(const DigestDeps& deps, Json seed, const chains::WorkPtr& work) {
	deps.chains.run_in_background(work, [deps, seed = std::move(seed)](chains::Step& step) { return Json::object({ { "article", seed_article(deps, seed, step) } }); });
}

}
