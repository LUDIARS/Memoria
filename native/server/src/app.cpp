#include "app.hpp"

#include <utility>

#include <memoria/shared/env.hpp>

#include "attendance/routes.hpp"
#include "db/open.hpp"
#include "error_log/routes.hpp"
#include "extension_rules/rules.hpp"
#include "health/routes.hpp"
#include "http/middleware.hpp"
#include "http/reply.hpp"
#include "http/route_table.hpp"
#include "implementation_notes/routes.hpp"
#include "jobs/routes.hpp"
#include "llm/llm_config.hpp"
#include "llm/routes.hpp"
#include "push/subscriptions.hpp"
#include "roadmap/routes.hpp"
#include "settings/routes.hpp"
#include "settings/store.hpp"
#include "staleness/routes.hpp"
#include "static_ui/routes.hpp"

namespace memoria::server {

namespace {

constexpr std::size_t kWorkerThreads = 8;

db::Database open_current(const ServerConfig& config) {
	db::Database database = db::open_database(config.data_dir);
	db::ensure_all_schemas(database);
	return database;
}

}

App::App(ServerConfig config, std::string version, portus::Logger log)
	: config_(std::move(config)), version_(std::move(version)), log_(std::move(log)), database_(open_current(config_)), error_log_(database_),
	  llm_({
		  .config = [this] { return llm::load_config(database_.with(settings::load), shared::read_env); },
		  .stop = is_stopping_,
		  .log = log_,
	  }),
	  queues_(log_), requests_(jobs::not_ported_requests(queues_)) {}

App::~App() {
	stop();
}

void App::stop() {
	*is_stopping_ = true;
	queues_.stop();
}

std::vector<portus::RouteDef> App::route_table() {
	//並びは Node 版 (server/index.ts) の登録の順
	http::Routes local;		//LLM 使用量の受け口より後ろ。同じ端末からだけ通す
	http::append(local, health::routes(version_));
	http::append(local, attendance::routes(database_, shared::read_env));
	http::append(local, implementation_notes::routes(database_));
	http::append(local, push::subscription_routes(database_));
	http::append(local, extension_rules::routes(database_));
	http::append(local, error_log::routes(error_log_));
	http::append(local, settings::routes(database_, config_, shared::read_env, is_stopping_));
	http::append(local, llm::routes(database_, config_, shared::read_env));
	http::append(local, jobs::routes(queues_));
	http::append(local, staleness::routes(database_));
	http::append(local, roadmap::routes(shared::read_env));
	http::append(local, health::corpus_manifest_routes());
	http::append(local, static_ui::routes(config_.public_dir()));

	http::Routes table;		//ここへ先に足すもの (しおり・日記・タスクなど) は、それぞれが自分の条件を持つ
	http::append(table, http::same_machine_only(std::move(local)));
	//本文はハンドラが自分で読む (クエリと混ぜない)
	for (portus::RouteDef& route : table) route.without_body_merge();
	return table;
}

portus::HttpServerOptions App::http_options() {
	portus::HttpServerOptions options;
	options.routes = route_table();
	options.middlewares = {
		error_log::capture_failures(error_log_), http::security_headers, http::api_cors, http::exceptions_to_500,
	};
	options.log = log_;
	options.worker_threads = kWorkerThreads;
	options.routing.strict_paths = true;
	options.routing.head_uses_get = true;
	const auto outside_layers = [](portus::Reply (*make)()) {
		return [make](const portus::RequestHead&) {
			portus::Reply reply = make();
			http::add_security_headers(reply);
			return reply;
		};
	};
	options.not_found = outside_layers(http::not_found_reply);
	options.internal_error = outside_layers(http::internal_error_reply);
	return options;
}

}
