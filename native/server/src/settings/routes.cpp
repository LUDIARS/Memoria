// Domain: http-api
#include "settings/routes.hpp"

#include <string>
#include <utility>
#include <vector>

#include <memoria/shared/path_text.hpp>
#include <portus/crypto.hpp>
#include <portus/text.hpp>
#include <portus/util.hpp>

#include "chains/routes.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "settings/ingest_key.hpp"
#include "settings/maps_key.hpp"
#include "settings/privacy.hpp"
#include "settings/setup_docs.hpp"
#include "settings/store.hpp"

namespace memoria::server::settings {

using portus::Json;
using portus::Reply;
using portus::RequestContext;
using portus::RouteDef;

namespace {

constexpr const char* kMapsKey = "maps.api_key";
constexpr const char* kMapsLane = "maps-key";
constexpr const char* kMapsTarget = "find";
constexpr const char* kIngestKey = "locations.ingest_key";
constexpr const char* kTutorialKey = "tutorial.completed_at";
constexpr std::size_t kIngestKeyBytes = 20;		//40 文字の 16 進。端末へ手で打てる長さ

const chains::Operation kFindMapsKey{ .number = 0x1840, .root = "maps-key-find", .timeout_ms = 310'000, .lane = kMapsLane, .is_same_machine_only = true, .is_durable = true };

//チェーンの記録に鍵を残さない。画面は、終わってから GET /api/maps/config で読む
Json without_key(const Json& reply) {
	return Json::object({ { "project", reply.at("project") }, { "picked", reply.at("picked") } });
}

Reply ok_reply() {
	return http::json_reply(Json::object({ { "ok", true } }));
}

std::string to_hex(std::string_view bytes) {
	constexpr char kDigits[] = "0123456789abcdef";
	std::string out;
	for (const char c : bytes) {
		const auto byte = static_cast<unsigned char>(c);
		out += kDigits[byte >> 4];
		out += kDigits[byte & 0x0f];
	}
	return out;
}

http::Routes doc_routes() {
	return {
		RouteDef("GET", "/api/setup-docs", [](RequestContext&) { return http::json_reply(setup_doc_list()); }),
		RouteDef("GET", "/api/setup-docs/{key}", [](RequestContext& ctx) {
			const auto doc = setup_doc(http::text_param(ctx, "key"));
			return doc ? http::json_reply(*doc) : http::error_reply("not found", 404);
		}),
	};
}

http::Routes privacy_routes(db::SharedDatabase& database, std::function<void()> on_activity_flags) {
	const auto view = [](db::Database& db) { return Json::object({ { "settings", privacy_view(load(db)) } }); };
	return {
		RouteDef("GET", "/api/privacy/settings", [&database, view](RequestContext&) { return http::json_reply(database.with(view)); }),
		RouteDef("PATCH", "/api/privacy/settings", [&database, view, on_activity_flags = std::move(on_activity_flags)](RequestContext& ctx) {
			const Json body = http::read_json_object(ctx);
			const Patch patch = privacy_patch(body);
			const Json saved = database.with([&](db::Database& db) {
				if (!patch.empty()) save(db, patch);
				return view(db);
			});
			if (body.find("activity_app_sampling_enabled") || body.find("activity_steam_enabled")) on_activity_flags();
			return http::json_reply(saved);
		}),
	};
}

http::Routes maps_routes(db::SharedDatabase& database, chains::Ledger& ledger) {
	const auto find = [&database](chains::Step& step) {
		return find_maps_key([stop = step.stop()](const std::vector<std::string>& args) { return run_gcloud(args, stop); },
			[&](const std::string& key) { database.with([&](db::Database& db) { save(db, { { kMapsKey, key } }); }); }, step);
	};
	return {
		//地図は画面 (ブラウザ) が直接読み込むので、鍵そのものを返す
		RouteDef("GET", "/api/maps/config", [&database](RequestContext&) {
			const std::string key = database.with(load).text(kMapsKey);
			return http::json_reply(Json::object({ { "apiKey", key }, { "hasKey", !key.empty() } }));
		}),
		RouteDef("PATCH", "/api/maps/config", [&database](RequestContext& ctx) {
			const Json key = http::read_json_object(ctx).at("apiKey");
			if (!key.is_string()) return http::error_reply("apiKey (string) required", 400);
			database.with([&](db::Database& db) { save(db, { { kMapsKey, std::string(portus::ecma_trim(key.as_string())) } }); });
			return ok_reply();
		}),
		//gcloud は数秒かかるので、DB の鍵は持たずに待つ
		chains::with_chain(RouteDef("POST", "/api/maps/config/auto-fetch", [find, &ledger](RequestContext&) {
			Json reply;
			try {
				(void)ledger.run_here(kMapsLane, kMapsTarget, [&](chains::Step& step) {
					reply = find(step).reply;
					return without_key(reply);
				});
			} catch (const MapsKeyMissing& missing) {
				reply = missing.found().reply;
			}
			return http::json_reply(reply);
		}), kFindMapsKey, [find, &ledger](const RequestContext&, const Json&) {
			return chains::Order{ kMapsTarget, [find, &ledger](const chains::WorkPtr& work) {
				ledger.run_in_background(work, [find](chains::Step& step) { return without_key(find(step).reply); });
			} };
		}, ledger),
	};
}

http::Routes tutorial_routes(db::SharedDatabase& database) {
	return {
		RouteDef("GET", "/api/tutorial/status", [&database](RequestContext&) {
			const std::string at = database.with(load).text(kTutorialKey);
			return http::json_reply(Json::object({ { "completed", !at.empty() }, { "completed_at", at.empty() ? Json() : Json(at) } }));
		}),
		RouteDef("POST", "/api/tutorial/complete", [&database](RequestContext&) {
			database.with([](db::Database& db) { save(db, { { kTutorialKey, portus::iso_time(portus::now_ms()) } }); });
			return ok_reply();
		}),
		RouteDef("POST", "/api/tutorial/reset", [&database](RequestContext&) {
			database.with([](db::Database& db) { save(db, { { kTutorialKey, "" } }); });
			return ok_reply();
		}),
	};
}

http::Routes ingest_key_routes(db::SharedDatabase& database, EnvLookup env) {
	return {
		RouteDef("GET", "/api/locations/settings", [&database, env = std::move(env)](RequestContext&) {
			const IngestKey key = ingest_key(database.with(load), env);
			return http::json_reply(Json::object({ { "has_key", !key.value.empty() }, { "key_preview", mask_key(key.value) }, { "source", key.source } }));
		}),
		//鍵の全体を返すのは、作った直後のこの応答だけ
		RouteDef("POST", "/api/locations/settings/regenerate", [&database](RequestContext&) {
			const std::string key = to_hex(portus::random_bytes(kIngestKeyBytes));
			database.with([&](db::Database& db) { save(db, { { kIngestKey, key } }); });
			return http::json_reply(Json::object({ { "key", key }, { "key_preview", mask_key(key) } }));
		}),
		RouteDef("DELETE", "/api/locations/settings/key", [&database](RequestContext&) {
			database.with([](db::Database& db) { save(db, { { kIngestKey, "" } }); });
			return ok_reply();
		}),
	};
}

http::Routes server_info_routes(const ServerConfig& config) {
	//Chrome 拡張は同じ PC の Memoria へ繋ぐので、どこから開いていても案内する先は localhost
	const Json info = Json::object({
		{ "port", config.port },
		{ "extension_url", "http://localhost:" + std::to_string(config.port) },
		{ "data_dir", shared::utf8_from_path(config.data_dir) },
		{ "platform", kPlatform },
	});
	return { RouteDef("GET", "/api/server/info", [info](RequestContext&) { return http::json_reply(info); }) };
}

}

http::Routes routes(db::SharedDatabase& database, const ServerConfig& config, EnvLookup env, chains::Ledger& ledger, std::function<void()> on_activity_flags) {
	http::Routes table = doc_routes();
	http::append(table, privacy_routes(database, std::move(on_activity_flags)));
	http::append(table, maps_routes(database, ledger));
	http::append(table, server_info_routes(config));
	http::append(table, tutorial_routes(database));
	http::append(table, ingest_key_routes(database, std::move(env)));
	return table;
}

}
