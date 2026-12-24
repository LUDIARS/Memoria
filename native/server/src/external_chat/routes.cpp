// Domain: memo-and-diary
#include "external_chat/routes.hpp"

#include <optional>
#include <string>
#include <vector>

#include "db/json_row.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"

namespace memoria::server::external_chat {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr double kDefaultLimit = 100;
constexpr double kMaxLimit = 200;

Json text_or_null(const Json& value) {
	return value.is_string() ? value : Json();
}

Reply keep(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string source = js::trimmed(body.at("source"));
	const std::string content = js::trimmed(body.at("content"));
	if (content.empty()) return http::error_reply("content required", 400);
	const Json& metadata = body.at("metadata");
	const bool has_metadata = metadata.is_object() || metadata.is_array();
	const std::int64_t added = database.with([&](db::Database& db) {
		return keep_message(db, { source.empty() ? "unknown" : source, text_or_null(body.at("conversation_id")), text_or_null(body.at("role")), content, has_metadata ? metadata : Json() });
	});
	return http::json_reply(Json::object({ { "id", added } }), 201);
}

Reply list(db::SharedDatabase& database, const RequestContext& ctx) {
	std::vector<Json> values;
	const std::optional<std::string> source = http::text_query(ctx, "source");
	if (source) values.emplace_back(*source);
	values.emplace_back(http::js_min(http::number_query(ctx, "limit", kDefaultLimit), kMaxLimit));
	values.emplace_back(http::js_max(0, http::number_query(ctx, "offset", 0)));
	const std::string sql = std::string("SELECT * FROM external_chat_messages") + (source ? " WHERE source = ?" : "") + " ORDER BY received_at DESC LIMIT ? OFFSET ?";
	Json items = database.with([&](db::Database& db) { return db::select_all(db, sql.c_str(), values); });
	return http::json_reply(Json::object({ { "items", std::move(items) } }));
}

}

std::int64_t keep_message(db::Database& db, const Message& message) {
	return db::execute(db, "INSERT INTO external_chat_messages (source, conversation_id, role, content, metadata_json) VALUES (?, ?, ?, ?, ?)", {
		message.source, message.conversation_id, message.role, message.text, message.metadata.is_null() ? Json() : Json(message.metadata.dump()),
	}).last_insert_rowid;
}

http::Routes routes(db::SharedDatabase& database) {
	return {
		portus::RouteDef("POST", "/api/external-chat/messages", [&database](RequestContext& ctx) { return keep(database, ctx); }),
		portus::RouteDef("GET", "/api/external-chat/messages", [&database](RequestContext& ctx) { return list(database, ctx); }),
	};
}

}
