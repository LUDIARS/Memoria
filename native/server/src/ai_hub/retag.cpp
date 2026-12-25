// Domain: ai-hub
#include "ai_hub/retag.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <future>
#include <limits>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

#include "ai_hub/articles.hpp"
#include "ai_hub/tags.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

constexpr std::size_t kBatch = 10;
constexpr std::size_t kMostAtOnce = 100;
constexpr std::size_t kEverything = std::numeric_limits<std::size_t>::max();

const chains::Part kSelect{ .name = "select", .failure = "storage-failed" };
const chains::Part kTagging{ .name = "tagging", .after = "select", .effect = portus::UnitEffect::committed };

chains::Part batch_part(std::size_t index) {
	return { .name = "batch", .key = std::to_string(index + 1), .is_required = false, .failure = "llm-failed", .effect = portus::UnitEffect::committed };
}

std::vector<Json> articles_to_tag(const DigestDeps& deps, const Json& id) {
	return deps.database.with([&](db::Database& db) {
		if (!id.is_number()) return list_without_suggested_tags(db).items();
		Json one = find_article(db, id.as_number());
		return one.is_null() ? std::vector<Json>{} : std::vector<Json>{ std::move(one) };
	});
}

//タグを替えたら true。LLM が 1 つも選ばなければ、前のまま
bool tag_one(const DigestDeps& deps, const Json& article, const runtime::StopFlag& stop) {
	const Json suggested = deps.writer.suggest_tags(article.at("title").as_string(), article.at("body_md").as_string(), stop);
	if (suggested.items().empty()) return false;
	Json projects = Json::array();
	for (const Json& tag : article.at("tags").items()) {
		if (tag.at("category").as_string() == kProjectCategory) projects.push_back(tag);
	}
	deps.database.with([&](db::Database& db) { set_tags(db, article.at("id").as_number(), merged_tags(projects, suggested)); });
	return true;
}

//first から 1 束。替えた数を updated に書く
void tag_batch(const DigestDeps& deps, const std::vector<Json>& articles, std::size_t first, std::size_t& updated, chains::Step& unit) {
	const std::size_t end = std::min(first + kBatch, articles.size());
	std::string problem;
	std::size_t failed = 0;
	for (std::size_t i = first; i < end; ++i) {
		try {
			if (tag_one(deps, articles[i], unit.stop())) ++updated;
		} catch (const std::exception& error) {
			++failed;
			problem = error.what();
			deps.log.warn("[ai-hub] could not tag an article: " + problem);
		}
	}
	if (failed == end - first) throw chains::Failure("llm-failed", true, problem);
	unit.result(Json::object({ { "updated", updated }, { "failed", end - first - updated } }));
}

std::size_t tag_all(const DigestDeps& deps, const std::vector<Json>& articles, std::launch policy, chains::Step& unit) {
	std::vector<std::size_t> updated((articles.size() + kBatch - 1) / kBatch);
	for (std::size_t i = 0; i < updated.size(); ++i) unit.plan(batch_part(i));
	std::vector<std::future<void>> tagging;
	for (std::size_t i = 0; i < updated.size(); ++i) {
		tagging.push_back(std::async(policy, [&, i] {
			(void)unit.attempt(batch_part(i), [&](chains::Step& batch) { tag_batch(deps, articles, i * kBatch, updated[i], batch); });
		}));
	}
	for (std::future<void>& one : tagging) one.get();
	return std::accumulate(updated.begin(), updated.end(), std::size_t{ 0 });
}

Json tag_again(const DigestDeps& deps, const Json& id, std::size_t most, std::launch policy, chains::Step& step) {
	step.plan(kSelect);
	step.plan(kTagging);
	std::size_t remaining = 0;
	const std::vector<Json> articles = step.run(kSelect, [&](chains::Step& unit) {
		std::vector<Json> out = articles_to_tag(deps, id);
		const std::size_t taken = std::min(most, out.size());
		remaining = out.size() - taken;
		out.resize(taken);
		unit.result(Json::object({ { "considered", taken }, { "remaining", remaining } }));
		return out;
	});
	const std::size_t updated = step.run(kTagging, [&](chains::Step& unit) { return tag_all(deps, articles, policy, unit); });
	return Json::object({ { "updated", updated }, { "considered", articles.size() }, { "remaining", remaining } });
}

}

Json retag(const DigestDeps& deps, const Json& id) {
	const Json done = deps.chains.run_here(kRetagLane, "", [&](chains::Step& step) { return tag_again(deps, id, kEverything, std::launch::deferred, step); });
	return Json::object({ { "updated", done.at("updated") }, { "considered", done.at("considered") } });
}

void start_retag(const DigestDeps& deps, const Json& id, const chains::WorkPtr& work) {
	deps.chains.run_in_background(work, [deps, id](chains::Step& step) { return tag_again(deps, id, kMostAtOnce, std::launch::async, step); });
}

}
