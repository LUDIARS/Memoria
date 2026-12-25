// Domain: word-clouds
#include "word_clouds/cloud_jobs.hpp"

#include <algorithm>
#include <exception>
#include <memory>
#include <string_view>
#include <utility>

#include "jobs/queue_turn.hpp"
#include "word_clouds/extract.hpp"
#include "word_clouds/store.hpp"

namespace memoria::server::word_clouds {

using portus::Json;

namespace {

const chains::Part kDocuments{ .name = "documents", .failure = "storage-failed" };
const chains::Part kWords{ .name = "words", .failure = "llm-failed", .after = "documents", .effect = portus::UnitEffect::committed };

std::size_t count_kept(const Json& words) {
	return static_cast<std::size_t>(std::ranges::count_if(words.items(), [](const Json& word) { return word.at("kept").as_bool(); }));
}

Json make_cloud(const CloudDeps& deps, const CloudOrder& order, jobs::QueueTurn& turn, chains::Step& step) {
	const auto give_up = [&](std::string_view reason) { deps.database.with([&](db::Database& db) { fail(db, order.id, reason); }); };
	step.run(kDocuments, [&](chains::Step& unit) { unit.result(Json::object({ { "id", order.id }, { "documents", order.documents } })); });
	step.plan(kWords);
	Json cloud;
	try {
		turn.run(step.stop(), [&] {
			step.run(kWords, [&](chains::Step& unit) {
				cloud = extract(deps.llm, order.label, order.docs, unit.stop());
				deps.database.with([&](db::Database& db) { save_result(db, order.id, cloud); });
				const Json& words = cloud.at("words");
				unit.result(Json::object({ { "words", words.items().size() }, { "kept", count_kept(words) } }));
			});
		});
	} catch (const std::exception& error) {
		give_up(error.what());
		throw;
	} catch (const runtime::Stopped&) {
		if (step.is_cancelled()) give_up("作成を取り消しました");
		throw;
	}
	return Json::object({ { "id", order.id }, { "label", order.label }, { "summary", cloud.at("summary") }, { "words", cloud.at("words") } });
}

}

void start_cloud(const CloudDeps& deps, CloudOrder order, const chains::WorkPtr& work) {
	const auto turn = std::make_shared<jobs::QueueTurn>(deps.queue, Json::object({ { "kind", "wordcloud" }, { "cloudId", order.id }, { "title", order.label } }));
	deps.chains.run_in_background(work, [deps, order = std::move(order), turn](chains::Step& step) { return make_cloud(deps, order, *turn, step); });
}

}
