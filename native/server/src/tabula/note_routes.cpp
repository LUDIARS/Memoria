// Domain: tabula-integration
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <utility>
#include <variant>

#include "http/reply.hpp"
#include "http/request.hpp"
#include "js/coerce.hpp"
#include "js/text.hpp"
#include "tabula/bookmark_document.hpp"
#include "tabula/connection.hpp"
#include "tabula/extracted_document.hpp"
#include "tabula/local_access.hpp"
#include "tabula/routes.hpp"
#include "tabula/saved_page.hpp"

namespace memoria::server::tabula {

using portus::Json;
using portus::Reply;
using portus::RequestContext;

namespace {

constexpr std::size_t kMaxParts = 20'000;
constexpr std::size_t kMaxTitleUnits = 200;
constexpr std::size_t kMaxBodyBytes = 16 * 1024 * 1024;
constexpr double kMaxSafeInteger = 9007199254740991;

//読めない本文は失敗 (502) にする
Json body_of(const RequestContext& ctx) {
	std::optional<Json> body = http::read_json(ctx);
	if (!body) throw std::runtime_error("invalid JSON body");
	return std::move(*body);
}

bool is_list(const Json& value) {
	return value.is_array() && value.items().size() <= kMaxParts;
}

//value ?? ""
Json or_empty(const Json& value) {
	return value.is_null() ? Json("") : value;
}

//title ?? ""。文字列でなければ失敗にする
std::string short_title(const Json& title) {
	if (!title.is_null() && !title.is_string()) throw std::runtime_error("title must be a string");
	return js::slice_units(title.as_string(), kMaxTitleUnits);
}

//result の後ろに、項目を足す (同じ名前があれば置き換える)
Json with_fields(Json result, const Json& fields) {
	for (const auto& [key, value] : fields.members()) result.set(key, value);
	return result;
}

double keep_messages(const NoteRouteDeps& deps, const Json& body) {
	return deps.database.with([&](db::Database& db) {
		lapilli::sqlite::Transaction transaction(db);
		double count = 0;
		for (const Json& message : body.at("messages").items()) {
			if (!has_text(message)) continue;
			deps.keep_message(db, {
				body.at("source").as_string(), body.at("conversation_id"), message.at("role"), message.at("text").as_string(),
				Json::object({ { "url", or_empty(body.at("url")) }, { "title", or_empty(body.at("title")) }, { "ts", message.at("ts") } }),
			});
			++count;
		}
		transaction.commit();
		return count;
	});
}

Reply from_chat(const NoteRouteDeps& deps, const RequestContext& ctx) {
	const Json body = body_of(ctx);
	const std::string& source = js::property(body, "source").as_string();
	const bool is_known = source == "chatgpt" || source == "claude" || source == "gemini";
	if (!is_known || !is_list(body.at("messages"))) return http::error_reply("invalid chat extraction", 400);
	const Document document = chat_document({
		.source = source, .url = or_empty(body.at("url")), .title = short_title(body.at("title")), .conversation_id = body.at("conversation_id"), .memo = body.at("memo"), .messages = body.at("messages"),
	});
	//先に Tabula へ写す。失敗したら、手元にも残さない
	const bool wants_note = body.at("also_create_note") != Json(false);
	Json result = wants_note ? deps.client.import(document) : Json::object();
	const Json note = result.at("note");
	const double saved = keep_messages(deps, body);
	return http::json_reply(with_fields(std::move(result), Json::object({ { "note", note }, { "messages_saved", saved } })), wants_note ? 201 : 200);
}

Reply from_notion(const NoteRouteDeps& deps, const RequestContext& ctx) {
	const Json body = body_of(ctx);
	const Json& url = js::property(body, "url");
	const Json& title = body.at("title");
	const Json& blocks = body.at("blocks");
	if (!url.is_string() || !title.is_string() || !is_list(blocks)) return http::error_reply("invalid Notion extraction", 400);
	Json result = deps.client.import(notion_document({ .url = url.as_string(), .title = short_title(title), .page_id = body.at("page_id"), .memo = body.at("memo"), .blocks = blocks }));
	Json bookmark_id;
	if (js::truthy(body.at("also_bookmark"))) bookmark_id = deps.database.with([&](db::Database& db) { return deps.ensure_bookmark(db, url.as_string(), title.as_string()); });
	return http::json_reply(with_fields(std::move(result), Json::object({ { "blocks_inserted", blocks.items().size() }, { "bookmark_id", bookmark_id } })), 201);
}

Reply from_text(TextNotes& notes, const RequestContext& ctx) {
	const std::variant<TextNote, std::string> checked = read_text_note(http::read_json_object(ctx));
	if (const std::string* const problem = std::get_if<std::string>(&checked)) return http::error_reply(*problem, 400);
	const Json result = notes.add(std::get<TextNote>(checked));
	return http::json_reply(result, result.at("created").as_bool() ? 201 : 200);
}

//保存したページから会話か Notion の本文を読み、文書にする。どちらでもないページは、そのまま写す
Reply reparse(const NoteRouteDeps& deps, const RequestContext& ctx) {
	const double id = http::number_param(ctx, "id");
	if (!(std::fabs(id) <= kMaxSafeInteger) || id != std::floor(id)) return http::error_reply("invalid id", 400);
	const Json bookmark = deps.database.with([&](db::Database& db) { return deps.find_bookmark(db, id); });
	if (bookmark.at("html_path").as_string().empty()) return http::error_reply("bookmark snapshot not found", 404);
	const std::optional<std::string> html = deps.read_snapshot(bookmark.at("html_path").as_string());
	if (!html) throw std::runtime_error("cannot read the saved snapshot");
	const Json body = body_of(ctx);
	const std::string& url = bookmark.at("url").as_string();
	const std::optional<std::string> url_source = chat_source_of(url);
	const Json& asked_kind = js::property(body, "kind");
	const std::string kind = !asked_kind.is_null() ? asked_kind.as_string() : url_source ? "chat" : is_notion_url(url) ? "notion" : "";
	const std::string source = body.at("chat_source").is_null() ? url_source.value_or("") : js::to_string(body.at("chat_source"));

	if (kind != "notion" && (kind != "chat" || source.empty())) {
		return http::json_reply(with_fields(deps.client.import(bookmark_document(bookmark, *html)), Json::object({ { "ok", true }, { "kind", "bookmark" } })), 201);
	}
	const bool is_chat = kind == "chat";
	const SavedPage page = is_chat ? read_chat_page(*html, source) : read_notion_page(*html);
	const std::string title = page.title.empty() ? bookmark.at("title").as_string() : page.title;
	const std::optional<std::string> page_id = notion_page_id(url);
	Document document = is_chat ? chat_document({ .source = source, .url = url, .title = title, .conversation_id = {}, .memo = body.at("memo"), .messages = page.parts })
		: notion_document({ .url = url, .title = title, .page_id = page_id ? Json(*page_id) : Json(), .memo = body.at("memo"), .blocks = page.parts });
	if (document.elements.items().empty()) return http::error_reply("snapshot contained no document", 422);
	document.snapshot_html = html;
	document.bookmark_url = url;
	return http::json_reply(with_fields(deps.client.import(document), Json::object({
		{ "ok", true }, { "kind", kind }, { "blocks_inserted", document.elements.items().size() }, { "messages_count", is_chat ? page.parts.items().size() : 0 },
	})), 201);
}

//前の版の文書の口。Tabula へ移ったことを知らせる
Reply moved(const EnvLookup& env) {
	const Connection connection = find_connection(env);
	return http::json_reply(Json::object({ { "error", "notes_moved_to_tabula" }, { "url", connection.is_local ? local_browser_path() : connection.browser.href() } }), 410);
}

}

http::Routes note_routes(const NoteRouteDeps& deps) {
	http::Routes routes = {
		{ "POST", "/api/notes/from-chat", [deps](RequestContext& ctx) { return from_chat(deps, ctx); } },
		{ "POST", "/api/notes/from-notion", [deps](RequestContext& ctx) { return from_notion(deps, ctx); } },
		{ "POST", "/api/notes/from-text", [&notes = deps.text_notes](RequestContext& ctx) { return from_text(notes, ctx); } },
		{ "POST", "/api/bookmarks/{id}/reparse", [deps](RequestContext& ctx) { return reparse(deps, ctx); } },
	};
	for (const char* const method : { "GET", "POST", "PUT", "PATCH", "DELETE" }) {
		routes.emplace_back(method, "/api/notes/{path:*}", [env = deps.env](RequestContext&) { return moved(env); });
	}
	for (portus::RouteDef& route : routes) route.with_body_limit(kMaxBodyBytes);
	return local_only_with_links(deps.env, failures_to_502(std::move(routes)));
}

}
