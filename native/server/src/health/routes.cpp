// Domain: http-api
#include "health/routes.hpp"

#include <utility>

#include "health/resident_memory.hpp"
#include "http/reply.hpp"

namespace memoria::server::health {

using portus::Json;
using portus::RequestContext;

namespace {

Json corpus_data(const char* id, const char* title, const char* path, const char* scope) {
	return Json::object({ { "id", id }, { "title", title }, { "path", path }, { "scope", scope } });
}

//横断の窓口 (Corpus) が読む自己紹介。scope が「人に見せてよい (multi) / 手元だけ (local)」の境目になる
Json corpus_manifest(const std::string& version) {
	return Json::object({
		{ "service", "memoria" },
		{ "displayName", "Memoria" },
		{ "version", version },
		{ "corpusApi", 1 },
		{ "health", "/api/health" },
		{ "data", Json::array({
			corpus_data("bookmarks", "ブックマーク", "/api/bookmarks", "multi"),
			corpus_data("dictionary", "辞書", "/api/dictionary", "multi"),
			corpus_data("dig", "ディグ", "/api/dig", "multi"),
			corpus_data("domains", "ドメイン辞書", "/api/domains", "multi"),
			corpus_data("diary", "日記", "/api/diary", "local"),
			corpus_data("weekly", "週次レポート", "/api/weekly", "local"),
			corpus_data("meals", "食事記録", "/api/meals", "local"),
			corpus_data("locations", "GPS 軌跡", "/api/locations", "local"),
			corpus_data("activity", "開発活動", "/api/activity/work-time", "local"),
		}) },
		{ "panels", Json::array() },
		{ "auth", "none" },
	});
}

}

http::Routes routes(const std::string& version) {
	const Json health = Json::object({ { "ok", true }, { "status", "ok" }, { "service", "memoria-server" }, { "version", version } });
	return {
		portus::RouteDef("GET", "/api/health", [health](RequestContext&) { return http::json_reply(health); }),
		//Node 版は JS のヒープの内訳も返す。C++ には無いので、Excubitor が省けるものとして扱う項目は出さない
		portus::RouteDef("GET", "/api/metrics/memory", [](RequestContext&) {
			const auto rss = resident_memory_bytes();
			return rss ? http::json_reply(Json::object({ { "rss", *rss } })) : http::error_reply("memory usage is not available", 500);
		}),
	};
}

http::Routes corpus_manifest_routes(const std::string& version) {
	return { portus::RouteDef("GET", "/.well-known/corpus-service.json", [manifest = corpus_manifest(version)](RequestContext&) { return http::json_reply(manifest); }) };
}

}
