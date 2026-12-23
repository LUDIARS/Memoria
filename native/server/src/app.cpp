#include "app.hpp"

#include <utility>

#include "db/open.hpp"
#include "error_log/routes.hpp"
#include "health/routes.hpp"
#include "http/middleware.hpp"
#include "http/reply.hpp"
#include "http/route_table.hpp"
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
	: config_(std::move(config)), version_(std::move(version)), log_(std::move(log)), database_(open_current(config_)), error_log_(database_) {}

std::vector<portus::RouteDef> App::route_table() {
	http::Routes table;
	//Node 版と同じ順。ここより前 (しおり・日記・タスクなど) は、それぞれが自分の条件を持つ
	http::append(table, http::same_machine_only(health::routes(version_)));
	http::append(table, http::same_machine_only(error_log::routes(error_log_)));
	http::append(table, http::same_machine_only(health::corpus_manifest_routes()));
	http::append(table, http::same_machine_only(static_ui::routes(config_.public_dir())));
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
