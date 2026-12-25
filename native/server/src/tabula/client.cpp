// Domain: tabula-integration
#include "tabula/client.hpp"

#include <stdexcept>

#include <portus/crypto.hpp>

#include "net/known_service.hpp"
#include "tabula/connection.hpp"

namespace memoria::server::tabula {

using portus::Json;

namespace {

constexpr int kTimeoutMs = 9'000;		//画面とほかのサービスは 10 秒で諦めるので、それより先に答える

//キーの順は、同じ中身から同じ鍵を作るために Node 版と揃える
Json bundle_of(const Document& document) {
	Json note = Json::object({
		{ "title", document.title }, { "kind", document.kind }, { "tags", document.tags }, { "source_kind", document.source_kind }, { "source_ref", document.source_ref },
	});
	if (document.bookmark_url) note.set("bookmark_url", *document.bookmark_url);
	Json bundle = Json::object({ { "note", std::move(note) }, { "blocks", document.elements } });
	if (document.snapshot_html) bundle.set("snapshotHtml", *document.snapshot_html);
	return bundle;
}

}

Json Client::import(const Document& document) const {
	const Connection connection = find_connection(env_);
	const Json bundle = bundle_of(document);
	const portus::FetchResponse response = net::call_service({
		.url = connection.base.href() + (connection.is_local ? "api/local/imports" : "api/imports"),
		.headers = request_headers(connection, Purpose::import, env_),
		.body = Json::object({ { "key", portus::hex(portus::sha256(bundle.dump())) }, { "bundle", bundle } }),
		.timeout_ms = kTimeoutMs,
	}, stop_);
	if (!response.ok()) throw std::runtime_error("Tabula import failed (HTTP " + std::to_string(response.status) + ")");
	Json result = net::service_json(response);
	if (!result.at("note").at("id").is_string() || !result.at("url").is_string()) throw std::runtime_error("Invalid Tabula response");
	if (connection.is_local) result.set("url", local_browser_path(result.at("note").at("id").as_string()));
	return result;
}

}
