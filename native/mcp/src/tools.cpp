// Domain: plugin-framework
#include "tools.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <string_view>
#include <utility>

#include <lapilli/url.hpp>
#include <portus/text.hpp>

#include "js/coerce.hpp"
#include "js/lower_case.hpp"
#include "js/text.hpp"

namespace memoria::mcp {

using portus::Json;
using server::js::to_lower_case;
using server::js::truthy;

namespace {

using Type = ArgumentType;

constexpr double kDefaultSearchResults = 20;
constexpr double kDefaultRecentBookmarks = 10;
constexpr double kDefaultLookBackDays = 7;
constexpr std::size_t kMaxHtmlUnits = 30'000;

//source にある項目だけを写す
Json pick(const Json& source, std::initializer_list<const char*> keys) {
	Json out = Json::object();
	for (const char* const key : keys) {
		if (const Json* value = source.find(key)) out.set(key, *value);
	}
	return out;
}

//answer[key]。無ければ答えの全体
const Json& part_or_all(const Json& answer, const char* key) {
	return answer.at(key).is_null() ? answer : answer.at(key);
}

std::size_t count_of(const Json& arguments, const char* key, double fallback) {
	return static_cast<std::size_t>(arguments.at(key).as_number(fallback));
}

std::string with_query(const std::string& path, const lapilli::url::QueryList& query) {
	return query.empty() ? path : path + "?" + lapilli::url::serialize_query(query);
}

std::string bookmark_path(const Json& arguments) {
	return "/api/bookmarks/" + server::js::to_string(arguments.at("id"));
}

Json search_bookmarks(const MemoriaClient& memoria, const Json& arguments) {
	static constexpr std::array<const char*, 4> kSearched = { "title", "url", "summary", "memo" };
	lapilli::url::QueryList query;
	if (truthy(arguments.at("category"))) query.emplace_back("category", arguments.at("category").as_string());
	const Json answer = memoria.get(with_query("/api/bookmarks", query));
	const std::string wanted = to_lower_case(arguments.at("query").as_string());
	const std::size_t limit = count_of(arguments, "limit", kDefaultSearchResults);
	Json found = Json::array();
	for (const Json& bookmark : answer.at("items").items()) {
		if (found.items().size() == limit) break;
		const bool is_match = std::ranges::any_of(kSearched, [&](const char* key) { return to_lower_case(bookmark.at(key).as_string()).find(wanted) != std::string::npos; });
		if (is_match) found.push_back(pick(bookmark, { "id", "url", "title", "summary", "categories", "last_accessed_at", "access_count" }));
	}
	return Json::object({ { "count", found.items().size() }, { "items", found } });
}

Json get_bookmark(const MemoriaClient& memoria, const Json& arguments) {
	Json bookmark = memoria.get(bookmark_path(arguments));
	if (!arguments.at("include_html").as_bool()) return bookmark;
	try {
		const std::string html = memoria.get_text(bookmark_path(arguments) + "/html");
		bookmark.set("html", server::js::slice_units(html, kMaxHtmlUnits));
		if (portus::utf16_length(html) > kMaxHtmlUnits) bookmark.set("html_truncated", true);
	} catch (const std::exception& error) {
		bookmark.set("html_error", error.what());
	}
	return bookmark;
}

Json save_url(const MemoriaClient& memoria, const Json& arguments) {
	const Json answer = memoria.post("/api/visits/bookmark", Json::object({ { "urls", Json::array({ arguments.at("url") }) } }));
	const Json::Array& results = answer.at("results").items();
	return results.empty() || results.front().is_null() ? answer : results.front();
}

Json list_categories(const MemoriaClient& memoria, const Json&) {
	return memoria.get("/api/categories").at("items");
}

Json get_unsaved_visits(const MemoriaClient& memoria, const Json& arguments) {
	return memoria.get("/api/visits/suggested?days=" + Json(arguments.at("days").as_number(kDefaultLookBackDays)).dump()).at("items");
}

Json recent_bookmarks(const MemoriaClient& memoria, const Json& arguments) {
	const Json answer = memoria.get("/api/bookmarks?sort=created_desc");
	const Json::Array& items = answer.at("items").items();
	const std::size_t count = std::min(items.size(), count_of(arguments, "limit", kDefaultRecentBookmarks));
	Json out = Json::array();
	for (std::size_t i = 0; i < count; ++i) out.push_back(pick(items[i], { "id", "url", "title", "summary", "categories", "created_at" }));
	return out;
}

Json add_task(const MemoriaClient& memoria, const Json& arguments) {
	Json task = pick(arguments, { "title", "details" });
	task.set("due_at", truthy(arguments.at("due_at")) ? arguments.at("due_at") : Json());
	task.set("share_actio", arguments.at("share_actio").as_bool());
	return part_or_all(memoria.post("/api/tasks", task), "task");
}

Json list_tasks(const MemoriaClient& memoria, const Json& arguments) {
	lapilli::url::QueryList query;
	if (arguments.at("status").is_string()) query.emplace_back("status", arguments.at("status").as_string());
	if (arguments.at("limit").is_number()) query.emplace_back("limit", arguments.at("limit").dump());
	const Json answer = memoria.get(with_query("/api/tasks", query));
	return answer.at("items").is_null() ? Json::array() : answer.at("items");
}

Json record_chat_message(const MemoriaClient& memoria, const Json& arguments) {
	return memoria.post("/api/external-chat/messages", pick(arguments, { "source", "content", "role", "conversation_id", "metadata" }));
}

Json add_implementation_note(const MemoriaClient& memoria, const Json& arguments) {
	Json note = pick(arguments, { "product", "title", "good_points", "bad_points" });
	note.set("shareable", arguments.at("shareable").as_bool());
	return part_or_all(memoria.post("/api/implementation-notes", note), "note");
}

Argument required_text(const char* name, const char* description = "") {
	return { .name = name, .is_required = true, .must_not_be_empty = true, .description = description };
}

Argument text(const char* name, const char* description = "") {
	return { .name = name, .description = description };
}

Argument count(const char* name, std::optional<int> max, const char* description = "") {
	return { .name = name, .type = Type::integer, .max = max, .description = description };
}

Argument flag(const char* name, const char* description = "") {
	return { .name = name, .type = Type::boolean, .description = description };
}

}

const std::vector<Tool>& all_tools() {
	static const std::vector<Tool> kTools = {
		{ "search_bookmarks", "Search Memoria bookmarks",
			"Substring search across title / url / summary / memo of saved bookmarks. Optionally filter by category. Use this whenever the user asks about something they may have saved before.",
			{ required_text("query", "Free-text query (case-insensitive substring match)"), text("category", "Optional exact category name to filter by"), count("limit", 100, "Max number of results (default 20)") },
			search_bookmarks },
		{ "get_bookmark", "Get bookmark detail", "Return full metadata for a single bookmark by id. Includes summary, categories, memo, and saved HTML excerpt.",
			{ { .name = "id", .type = Type::integer, .is_required = true }, flag("include_html", "Whether to include the saved HTML body (truncated to ~30 KB).") }, get_bookmark },
		{ "save_url", "Save a URL as a Memoria bookmark",
			"Tell Memoria to fetch and bookmark the given URL. Returns the new bookmark id (queued for summary). If the URL is already saved, returns the existing id.",
			{ { .name = "url", .type = Type::web_address, .is_required = true } }, save_url },
		{ "list_categories", "List Memoria categories", "Return all categories with bookmark counts.", {}, list_categories },
		{ "get_unsaved_visits", "List unsaved visits in the last N days",
			"Return visited but un-bookmarked URLs, with a \"miss-bookmark\" score that gets higher when the same domain or path prefix already exists in the library.",
			{ count("days", 365, "Look-back window in days (default 7).") }, get_unsaved_visits },
		{ "recent_bookmarks", "List recent bookmarks", "Return the most recently saved bookmarks ordered by save time.", { count("limit", 50) }, recent_bookmarks },
		{ "add_task", "Add a Memoria task", "Create a short todo item in Memoria. Use this when the user asks to remember a next action or task.",
			{ required_text("title", "Task title"), text("details", "Optional details"), text("due_at", "Optional ISO8601 due date/time"), flag("share_actio", "Actio へシェアする対象として扱うか") }, add_task },
		{ "list_tasks", "List Memoria tasks", "Return recent Memoria tasks, optionally filtered by status.",
			{ { .name = "status", .choices = { "todo", "doing", "done" } }, count("limit", 100) }, list_tasks },
		{ "record_chat_message", "Record an external chat message", "Store a message from web Claude, web Gemini, or another chat client into Memoria.",
			{ required_text("source", "Source name, e.g. claude-web or gemini-web"), required_text("content", "Message text"), text("role", "Optional role such as user or assistant"),
				text("conversation_id", "Optional external conversation id"), { .name = "metadata", .type = Type::object, .description = "Optional metadata object" } },
			record_chat_message },
		{ "add_implementation_note", "実装自慢を追加する", "自分の開発プロダクトについて、良かった点や悪かった点を Memoria に記録します。",
			{ required_text("product"), required_text("title"), text("good_points"), text("bad_points"), flag("shareable") }, add_implementation_note },
	};
	return kTools;
}

}
