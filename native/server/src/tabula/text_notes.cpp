// Domain: tabula-integration
#include "tabula/text_notes.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include <portus/text.hpp>

#include "db/json_row.hpp"

namespace memoria::server::tabula {

using portus::Json;

namespace {

constexpr std::size_t kMaxIdUnits = 200;
constexpr std::size_t kMaxTitleUnits = 200;
constexpr std::size_t kMaxSourceLength = 64;
constexpr std::size_t kMaxMarkdownBytes = 200 * 1024;

bool is_blank(const Json& value) {
	return portus::ecma_trim(value.as_string()).empty();
}

bool is_source_name(const std::string& name) {
	return !name.empty() && name.size() <= kMaxSourceLength
		&& std::ranges::all_of(name, [](char one) { return (one >= 'a' && one <= 'z') || (one >= '0' && one <= '9') || one == '-'; });
}

Json view(const std::string& external_id, const Json& note_id, const Json& url, bool is_created) {
	return Json::object({ { "note", Json::object({ { "id", note_id } }) }, { "url", url }, { "external_id", external_id }, { "created", is_created } });
}

}

std::variant<TextNote, std::string> read_text_note(const Json& body) {
	const std::string& external_id = body.at("external_id").as_string();
	const std::string& title = body.at("title").as_string();
	if (is_blank(body.at("external_id")) || portus::utf16_length(external_id) > kMaxIdUnits) return "external_id must be 1..200 chars";
	if (!is_source_name(body.at("source").as_string())) return "invalid source";
	if (is_blank(body.at("title"))) return "title is required";
	if (portus::utf16_length(title) > kMaxTitleUnits) return "title exceeds 200 chars";
	if (is_blank(body.at("markdown"))) return "markdown is required";
	if (body.at("markdown").as_string().size() > kMaxMarkdownBytes) return "markdown exceeds 200KB";
	return TextNote{ external_id, title, body.at("markdown").as_string(), body.at("source").as_string() };
}

std::optional<Json> TextNotes::find(const std::string& external_id) {
	const Json row = database_.with([&](db::Database& db) { return db::select_one(db, "SELECT note_id, note_url FROM external_notes WHERE external_id = ?", { external_id }); });
	return row.is_null() ? std::nullopt : std::optional(view(external_id, row.at("note_id"), row.at("note_url"), false));
}

Json TextNotes::import_new(const TextNote& note) {
	Document document;
	document.title = note.title;
	document.tags.push_back(note.source);
	document.source_kind = "text";
	document.source_ref = note.external_id;
	document.elements.push_back(Json::object({ { "block_type", "text" }, { "text", note.markdown } }));
	const Json result = import_(document);
	const Json& id = result.at("note").at("id");
	database_.with([&](db::Database& db) {
		db::execute(db, "INSERT OR IGNORE INTO external_notes (external_id, source, note_id, note_url) VALUES (?, ?, ?, ?)", { note.external_id, note.source, id, result.at("url") });
	});
	Json saved = find(note.external_id).value();
	saved.set("created", saved.at("note").at("id") == id);
	return saved;
}

Json TextNotes::add(const TextNote& note) {
	std::promise<Json> promise;
	std::shared_future<Json> earlier;
	{
		const std::lock_guard lock(mutex_);
		//調べてから印を付けるまでを分けない。分けると、先の 1 つが終わった直後に 2 つ目を作ってしまう
		if (std::optional<Json> known = find(note.external_id)) return std::move(*known);
		const auto [running, is_first] = running_.try_emplace(note.external_id);
		if (is_first) running->second = promise.get_future().share();
		else earlier = running->second;
	}
	if (earlier.valid()) {
		Json result = earlier.get();
		result.set("created", false);
		return result;
	}
	const auto finish = [&] {
		const std::lock_guard lock(mutex_);
		running_.erase(note.external_id);
	};
	try {
		Json result = import_new(note);
		promise.set_value(result);
		finish();
		return result;
	} catch (...) {
		promise.set_exception(std::current_exception());
		finish();
		throw;
	}
}

}
