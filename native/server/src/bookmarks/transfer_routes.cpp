// Domain: memo-and-diary
#include "bookmarks/transfer_routes.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <portus/text.hpp>
#include <portus/util.hpp>

#include "bookmarks/store.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"

namespace memoria::server::bookmarks {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr int kExportVersion = 1;
constexpr const char* kExportedColumns[] = { "url", "title", "summary", "memo", "categories", "created_at", "last_accessed_at", "access_count" };

//ids があれば、その順に。無ければ全部
Json select_for_export(db::Database& db, const Json& ids) {
	if (!ids.is_array()) return list(db);
	Json out = Json::array();
	for (const Json& wanted : ids.items()) {
		const double id = js::to_number(wanted);
		if (!std::isfinite(id)) continue;
		if (Json row = find(db, id); !row.is_null()) out.push_back(std::move(row));
	}
	return out;
}

Json exported(const HtmlFiles& files, const Json& bookmark, bool with_html) {
	Json out = Json::object();
	for (const char* column : kExportedColumns) out.set(column, bookmark.at(column));
	if (with_html) {
		const std::optional<std::string> html = files.read(bookmark.at("html_path").as_string());
		out.set("html", html ? Json(portus::utf8_decode_lossy(*html, false)) : Json());
	}
	return out;
}

Reply export_bookmarks(db::SharedDatabase& database, const HtmlFiles& files, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const Json* include_html = body.find("includeHtml");
	const bool with_html = !include_html || !include_html->is_bool() || include_html->as_bool();
	const Json selected = database.with([&](db::Database& db) { return select_for_export(db, body.at("ids")); });
	Json items = Json::array();
	for (const Json& bookmark : selected.items()) items.push_back(exported(files, bookmark, with_html));
	return http::json_reply(Json::object({
		{ "version", kExportVersion }, { "exported_at", portus::iso_time(portus::now_ms()) }, { "bookmarks", std::move(items) },
	}));
}

ImportedBookmark read_imported(const Json& item) {
	ImportedBookmark out;
	out.url = item.at("url").as_string();
	out.title = js::string_only(item.at("title")).value_or(out.url);
	out.summary = js::string_only(item.at("summary"));
	out.memo = item.at("memo").as_string();
	std::ranges::transform(item.at("categories").items(), std::back_inserter(out.categories), js::to_string);
	return out;
}

//もうある URL なら nullopt
std::optional<std::int64_t> import_one(db::SharedDatabase& database, const HtmlFiles& files, const Json& item) {
	ImportedBookmark bookmark = read_imported(item);
	if (database.with([&](db::Database& db) { return find_by_url(db, bookmark.url).has_value(); })) return std::nullopt;
	if (const std::string& html = item.at("html").as_string(); !html.empty()) bookmark.html_file = files.save(html);
	try {
		return database.with([&](db::Database& db) { return insert_imported(db, bookmark); });
	} catch (...) {
		files.remove(bookmark.html_file);
		throw;
	}
}

Reply import_bookmarks(db::SharedDatabase& database, const HtmlFiles& files, const RequestContext& ctx) {
	const std::optional<Json> body = http::read_json(ctx);
	if (!body || !body->at("bookmarks").is_array()) return http::error_reply("bookmarks[] required", 400);
	int skipped = 0;
	Json ids = Json::array();
	for (const Json& item : body->at("bookmarks").items()) {
		if (item.at("url").as_string().empty()) continue;
		if (const auto id = import_one(database, files, item)) ids.push_back(*id);
		else ++skipped;
	}
	const std::size_t imported = ids.items().size();
	return http::json_reply(Json::object({ { "imported", imported }, { "skipped", skipped }, { "ids", std::move(ids) } }));
}

}

http::Routes transfer_routes(db::SharedDatabase& database, const HtmlFiles& files) {
	return {
		portus::RouteDef("POST", "/api/export", [&database, &files](RequestContext& ctx) { return export_bookmarks(database, files, ctx); }),
		portus::RouteDef("POST", "/api/import", [&database, &files](RequestContext& ctx) { return import_bookmarks(database, files, ctx); })
			.with_body_limit(kMaxImportBytes),
	};
}

}
