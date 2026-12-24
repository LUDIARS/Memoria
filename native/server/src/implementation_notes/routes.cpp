// Domain: memo-and-diary
#include "implementation_notes/routes.hpp"

#include <string>
#include <utility>
#include <vector>

#include <portus/text.hpp>

#include "db/json_row.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"

namespace memoria::server::implementation_notes {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kDefaultLimit = 100;
constexpr double kMaxLimit = 200;
constexpr const char* kTextColumns[] = { "product", "title", "good_points", "bad_points", "attachment_type", "attachment_value" };

Json find(db::Database& db, double id) {
	return db::select_one(db, "SELECT * FROM implementation_notes WHERE id = ?", { id });
}

Json list(db::Database& db, double limit, double offset, const std::optional<std::string>& shareable) {
	if (!shareable) return db::select_all(db, "SELECT * FROM implementation_notes ORDER BY created_at DESC LIMIT ? OFFSET ?", { limit, offset });
	const int wanted = *shareable == "1" || *shareable == "true" ? 1 : 0;
	return db::select_all(db, "SELECT * FROM implementation_notes WHERE shareable = ? ORDER BY created_at DESC LIMIT ? OFFSET ?", { wanted, limit, offset });
}

Json text_or_null(std::string text) {
	return text.empty() ? Json() : Json(std::move(text));
}

Json insert(db::Database& db, const std::string& title, const Json& body) {
	const auto added = db::execute(db, R"sql(
		INSERT INTO implementation_notes (product, title, good_points, bad_points, attachment_type, attachment_value, shareable)
		VALUES (?, ?, ?, ?, ?, ?, ?))sql", {
		js::trimmed(body.at("product")), title, js::trimmed(body.at("good_points")), js::trimmed(body.at("bad_points")),
		text_or_null(js::trimmed(body.at("attachment_type"))), text_or_null(js::trimmed(body.at("attachment_value"))),
		js::truthy(body.at("shareable")) ? 1 : 0,
	});
	return find(db, static_cast<double>(added.last_insert_rowid));
}

//来た項目だけを直す。1 つも無ければ、更新の時刻も動かさない
void update(db::Database& db, double id, const Json& body) {
	std::string assignments;
	std::vector<Json> values;
	const auto assign = [&](const std::string& column, Json value) {
		assignments += column + " = ?, ";
		values.push_back(std::move(value));
	};
	for (const char* column : kTextColumns) {
		if (const Json& value = body.at(column); value.is_string()) assign(column, std::string(portus::ecma_trim(value.as_string())));
	}
	if (const Json& value = body.at("shareable"); value.is_bool()) assign("shareable", value.as_bool() ? 1 : 0);
	if (values.empty()) return;
	values.emplace_back(id);
	db::execute(db, ("UPDATE implementation_notes SET " + assignments + "updated_at = datetime('now') WHERE id = ?").c_str(), values);
}

Reply note_reply(Json note, int status = 200) {
	return http::json_reply(Json::object({ { "note", std::move(note) } }), status);
}

Reply get_list(db::SharedDatabase& database, const RequestContext& ctx) {
	const double limit = http::js_min(http::number_query(ctx, "limit", kDefaultLimit), kMaxLimit);
	const double offset = http::js_max(0, http::number_query(ctx, "offset", 0));
	Json items = database.with([&](db::Database& db) { return list(db, limit, offset, ctx.query_first("shareable")); });
	return http::json_reply(Json::object({ { "items", std::move(items) } }));
}

Reply create(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string title = js::trimmed(body.at("title"));
	if (title.empty()) return http::error_reply("title required", 400);
	return note_reply(database.with([&](db::Database& db) { return insert(db, title, body); }), 201);
}

Reply patch(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	return database.with([&](db::Database& db) {
		if (find(db, id).is_null()) return http::error_reply("not found", 404);
		update(db, id, http::read_json_object(ctx));
		return note_reply(find(db, id));
	});
}

Reply remove(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const bool removed = database.with([&](db::Database& db) { return db::execute(db, "DELETE FROM implementation_notes WHERE id = ?", { id }).changes > 0; });
	return removed ? http::json_reply(Json::object({ { "ok", true } })) : http::error_reply("not found", 404);
}

}

http::Routes routes(db::SharedDatabase& database) {
	const auto bind = [&database](Reply (*handle)(db::SharedDatabase&, const RequestContext&)) {
		return [&database, handle](RequestContext& ctx) { return handle(database, ctx); };
	};
	return {
		portus::RouteDef("GET", "/api/implementation-notes", bind(get_list)),
		portus::RouteDef("POST", "/api/implementation-notes", bind(create)),
		portus::RouteDef("PATCH", "/api/implementation-notes/{id}", bind(patch)),
		portus::RouteDef("DELETE", "/api/implementation-notes/{id}", bind(remove)),
	};
}

}
