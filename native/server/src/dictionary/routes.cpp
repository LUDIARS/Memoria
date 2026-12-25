// Domain: memo-and-diary
#include "dictionary/routes.hpp"

#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include <lapilli/url.hpp>
#include <portus/text.hpp>

#include "dictionary/stopwords.hpp"
#include "dictionary/store.hpp"
#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"

namespace memoria::server::dictionary {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

Reply items_reply(Json items) {
	return http::json_reply(Json::object({ { "items", std::move(items) } }));
}

bool is_source_kind(const Json& kind) {
	return kind == Json("cloud") || kind == Json("dig") || kind == Json("bookmark");
}

struct Upserted {
	std::int64_t id = 0;
	bool existed = false;
};

//同じ語がもうあれば、来た説明と覚え書きだけを書き足す
Upserted upsert(db::Database& db, const std::string& term, const Json& body) {
	const Json& definition = body.at("definition");
	const Json& notes = body.at("notes");
	const std::optional<std::int64_t> existing = find_by_term(db, term);
	if (!existing) return { insert(db, term, definition, notes), false };
	Json changes = Json::object();
	if (definition.is_string()) changes.set("definition", definition);
	if (notes.is_string()) changes.set("notes", notes);
	update(db, static_cast<double>(*existing), changes);
	return { *existing, true };
}

Reply upserted_reply(const Upserted& entry) {
	return http::json_reply(Json::object({ { "id", entry.id }, { "existed", entry.existed } }));
}

Reply create(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string term = js::trimmed(body.at("term"));
	if (term.empty()) return http::error_reply("term required", 400);
	return upserted_reply(database.with([&](db::Database& db) { return upsert(db, term, body); }));
}

Reply create_from_source(db::SharedDatabase& database, const RequestContext& ctx) {
	const Json body = http::read_json_object(ctx);
	const std::string term = js::trimmed(body.at("term"));
	if (term.empty()) return http::error_reply("term required", 400);
	if (!is_source_kind(body.at("source_kind"))) return http::error_reply("source_kind required", 400);
	const Json* source_id = body.find("source_id");
	if (!source_id || source_id->is_null() || !std::isfinite(js::to_number(*source_id))) return http::error_reply("source_id required", 400);
	return upserted_reply(database.with([&](db::Database& db) {
		const Upserted entry = upsert(db, term, body);
		add_link(db, static_cast<double>(entry.id), { body.at("source_kind").as_string(), js::to_number(*source_id) });
		return entry;
	}));
}

Reply show(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json entry = database.with([&](db::Database& db) { return find(db, id); });
	return entry.is_null() ? http::error_reply("not found", 404) : http::json_reply(entry);
}

Reply edit(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json body = http::read_json_object(ctx);
	return database.with([&](db::Database& db) {
		if (find(db, id).is_null()) return http::error_reply("not found", 404);
		if (body.at("term").is_string()) {
			const std::string term = js::trimmed(body.at("term"));
			if (term.empty()) return http::error_reply("term required", 400);
			const std::optional<std::int64_t> same = find_by_term(db, term);
			if (same && static_cast<double>(*same) != id) return http::error_reply("同じ用語がもうあります", 409);
		}
		update(db, id, body);
		return http::json_reply(find(db, id));
	});
}

Reply link(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const Json body = http::read_json_object(ctx);
	return database.with([&](db::Database& db) {
		if (find(db, id).is_null()) return http::error_reply("not found", 404);
		if (!is_source_kind(body.at("source_kind"))) return http::error_reply("source_kind must be cloud|dig|bookmark", 400);
		const Json* source_id = body.find("source_id");
		if (!source_id || source_id->is_null() || !std::isfinite(js::to_number(*source_id))) return http::error_reply("source_id required", 400);
		add_link(db, id, { body.at("source_kind").as_string(), js::to_number(*source_id) });
		return http::json_reply(Json::object({ { "ok", true } }));
	});
}

Reply unlink(db::SharedDatabase& database, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	const std::string kind = http::text_query(ctx, "source_kind").value_or("");
	if (!is_source_kind(kind)) return http::error_reply("source_kind required", 400);
	const std::optional<std::string> given = ctx.query_first("source_id");
	const std::optional<double> source_id = given ? portus::js_number(*given) : std::nullopt;
	if (!source_id || !std::isfinite(*source_id)) return http::error_reply("source_id required", 400);
	database.with([&](db::Database& db) { remove_link(db, id, { kind, *source_id }); });
	return http::json_reply(Json::object({ { "ok", true } }));
}

Reply hide_word(db::SharedDatabase& database, const RequestContext& ctx) {
	const std::string word = js::trimmed(http::read_json_object(ctx).at("word"));
	if (word.empty()) return http::error_reply("word required", 400);
	database.with([&](db::Database& db) { add_stopword(db, word); });
	return http::json_reply(Json::object({ { "ok", true }, { "word", word } }));
}

Reply unhide_word(db::SharedDatabase& database, const RequestContext& ctx) {
	//経路の変数はもう戻してあるが、Node 版はもう一度戻す (「%」の入った語は、二重に包んで送らないと読めない)
	const std::optional<std::string> word = lapilli::url::decode_uri_component(http::text_param(ctx, "word"));
	if (!word) return http::error_reply("word is not a valid URI component", 400);
	return http::json_reply(Json::object({ { "ok", database.with([&](db::Database& db) { return remove_stopword(db, *word); }) } }));
}

}

http::Routes routes(db::SharedDatabase& database) {
	const auto route = [&database](const char* method, const char* path, Reply (*handler)(db::SharedDatabase&, const RequestContext&)) {
		return portus::RouteDef(method, path, [&database, handler](RequestContext& ctx) { return handler(database, ctx); });
	};
	return {
		route("GET", "/api/dictionary", [](db::SharedDatabase& own, const RequestContext& ctx) {
			const std::string search(portus::ecma_trim(http::text_query(ctx, "q").value_or("")));
			return items_reply(own.with([&](db::Database& db) { return list(db, search); }));
		}),
		route("GET", "/api/dictionary/{id}", show),
		route("GET", "/api/stopwords", [](db::SharedDatabase& own, const RequestContext&) { return items_reply(own.with(list_stopwords)); }),
		route("POST", "/api/stopwords", hide_word),
		route("DELETE", "/api/stopwords/{word}", unhide_word),
		route("POST", "/api/dictionary", create),
		route("PATCH", "/api/dictionary/{id}", edit),
		route("DELETE", "/api/dictionary/{id}", [](db::SharedDatabase& own, const RequestContext& ctx) {
			own.with([id = http::number_param(ctx, "id")](db::Database& db) { remove(db, id); });
			return http::json_reply(Json::object({ { "ok", true } }));
		}),
		route("POST", "/api/dictionary/{id}/links", link),
		route("DELETE", "/api/dictionary/{id}/links", unlink),
		route("POST", "/api/dictionary/upsert-from-source", create_from_source),
	};
}

}
