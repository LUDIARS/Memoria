// Domain: ai-hub
#include "ai_hub/transcribe.hpp"

#include <exception>
#include <utility>

#include "ai_hub/articles.hpp"
#include "js/coerce.hpp"

namespace memoria::server::ai_hub {

using portus::Json;

namespace {

const chains::Part kImport{ .name = "import", .failure = "tabula-unavailable", .effect = portus::UnitEffect::committed };
const chains::Part kRemember{ .name = "remember", .failure = "storage-failed", .after = "import", .effect = portus::UnitEffect::committed };

Json carry(const TranscribeDeps& deps, const Json& article, chains::Step& step) {
	step.plan(kImport);
	step.plan(kRemember);
	Json reply = step.run(kImport, [&](chains::Step& unit) {
		try {
			Json out = deps.send(article);
			unit.result(Json::object({ { "noteId", out.at("note").at("id").as_string() } }));
			return out;
		} catch (const std::exception& error) {
			throw chains::Failure("tabula-unavailable", true, error.what(), portus::UnitEffect::unknown);		//返事だけが届かなかったのかもしれない
		}
	});
	step.run(kRemember, [&](chains::Step&) {
		deps.database.with([&](db::Database& db) { set_note(db, article.at("id").as_number(), reply.at("note").at("id").as_string()); });
	});
	return reply;
}

}

Json transcribe(const TranscribeDeps& deps, const Json& article) {
	return deps.chains.run_here(kTranscribeLane, js::to_string(article.at("id")), [&](chains::Step& step) { return carry(deps, article, step); });
}

void start_transcribe(const TranscribeDeps& deps, Json article, const chains::WorkPtr& work) {
	deps.chains.run_in_background(work, [deps, article = std::move(article)](chains::Step& step) {
		const Json reply = carry(deps, article, step);
		return Json::object({ { "note", Json::object({ { "id", reply.at("note").at("id").as_string() } }) }, { "url", reply.at("url").as_string() } });
	});
}

}
