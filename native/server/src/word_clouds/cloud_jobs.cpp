// Domain: word-clouds
#include "word_clouds/cloud_jobs.hpp"

#include <exception>

#include "word_clouds/extract.hpp"
#include "word_clouds/store.hpp"

namespace memoria::server::word_clouds {

using portus::Json;

void enqueue_cloud(const CloudDeps& deps, double id, const std::string& docs, const std::string& label) {
	deps.queue.enqueue(Json::object({ { "kind", "wordcloud" }, { "cloudId", id }, { "title", label } }), [deps, id, docs, label] {
		try {
			const Json result = extract(deps.llm, label, docs);
			deps.database.with([&](db::Database& db) { save_result(db, id, result); });
		} catch (const std::exception& error) {
			deps.database.with([&](db::Database& db) { fail(db, id, error.what()); });
			throw;
		}
	});
}

}
