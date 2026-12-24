// Domain: ai-hub
#include "llm/routes.hpp"

#include <string>
#include <utility>

#include <memoria/shared/path_text.hpp>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "http/scoped_access.hpp"
#include "llm/catalog.hpp"
#include "llm/llm_config.hpp"
#include "llm/personal_settings.hpp"
#include "settings/store.hpp"

namespace memoria::server::llm {

using portus::Json;
using portus::RequestContext;
using portus::RouteDef;

namespace {

//設定に関わらず変わらない部分: 選べる仕事・LLM・モデル
void add_catalog(Json& out) {
	Json tasks = Json::array();
	for (const TaskInfo& task : all_tasks()) tasks.push_back(task.name);
	Json providers = Json::array();
	Json models = Json::object();
	Json defaults = Json::object();
	for (const ProviderInfo& provider : all_providers()) {
		providers.push_back(Json::object({
			{ "key", provider.name }, { "label", provider.label }, { "kind", kind_name(provider.kind) },
			{ "supportsTools", provider.supports_tools }, { "supportsModel", provider.supports_model },
		}));
		Json options = Json::array();
		for (const ModelOption& model : provider.models) options.push_back(Json::object({ { "id", model.id }, { "label", model.label } }));
		models.set(std::string(provider.name), std::move(options));
		if (!provider.default_model.empty()) defaults.set(std::string(provider.name), provider.default_model);
	}
	out.set("tasks", std::move(tasks));
	out.set("providers", std::move(providers));
	out.set("provider_models", std::move(models));
	out.set("provider_default_model", std::move(defaults));
}

Json config_view(const settings::Values& values, const ServerConfig& server, const EnvLookup& env) {
	Json config = masked_view(load_config(values, env));
	add_personal_view(config, values);
	Json out = Json::object({ { "config", std::move(config) } });
	add_catalog(out);
	out.set("runtime", Json::object({ { "port", server.port }, { "data_dir", shared::utf8_from_path(server.data_dir) }, { "platform", kPlatform } }));
	return out;
}

}

http::Routes routes(db::SharedDatabase& database, const ServerConfig& server, const EnvLookup& env) {
	return http::require_scope(http::Scope::admin, env, {
		RouteDef("GET", "/api/llm/config", [&database, server, env](RequestContext&) {
			return http::json_reply(config_view(database.with(settings::load), server, env));
		}),
		RouteDef("PATCH", "/api/llm/config", [&database](RequestContext& ctx) {
			const Json body = http::read_json_object(ctx);
			settings::Patch patch = config_patch(body);
			add_personal_patch(patch, body);
			database.with([&](db::Database& db) { settings::save(db, patch); });
			return http::json_reply(Json::object({ { "ok", true } }));
		}),
	});
}

}
