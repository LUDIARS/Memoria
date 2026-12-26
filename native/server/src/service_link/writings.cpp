// Domain: service-link
#include "service_link/writings.hpp"

#include <exception>
#include <optional>
#include <string>
#include <utility>
#include <variant>

#include "ai_hub/knowledge_import.hpp"
#include "diary/sections.hpp"
#include "http/request.hpp"

namespace memoria::server::service_link {

using portus::Json;

namespace {

constexpr std::size_t kQuickAtOnce = 8;
constexpr std::size_t kNotesAtOnce = 2;		//Tabula を 9 秒まで待つので、働き手の糸をふさがない数にする

Refused invalid(const std::string& message) {
	return { ErrorCode::invalid_argument, false, message };
}

//形の合ったものを取り出す。違えば、その理由で断る
template <class Value>
Value checked(std::variant<Value, std::string> read) {
	if (const auto* problem = std::get_if<std::string>(&read)) throw invalid(*problem);
	return std::get<Value>(std::move(read));
}

struct SectionName {
	std::string date;
	std::string source;
};

SectionName section_name(const Json& params) {
	SectionName out{ params.at("date").as_string(), params.at("source").as_string() };
	if (!http::looks_like_date(out.date)) throw invalid("invalid date");
	if (!diary::is_section_source(out.source)) throw invalid("invalid source");
	return out;
}

Json read_section(db::SharedDatabase& database, const Json& params) {
	const SectionName name = section_name(params);
	Json section = database.with([&](db::Database& db) { return diary::find_section(db, name.date, name.source); });
	if (section.is_null()) throw Refused(ErrorCode::not_found, false, "not found");
	return section;
}

Json put_section(db::SharedDatabase& database, const Json& params) {
	const SectionName name = section_name(params);
	const diary::Section section = checked(diary::read_section(params));
	return database.with([&](db::Database& db) { return diary::put_section(db, name.date, name.source, section); });
}

Json import_note(tabula::TextNotes& notes, const Json& params) {
	const tabula::TextNote note = checked(tabula::read_text_note(params));
	try {
		return notes.add(note);
	} catch (const std::exception& error) {
		throw Refused(ErrorCode::tabula_unavailable, true, error.what());
	}
}

Json import_article(db::SharedDatabase& database, const Json& params) {
	const std::string& key = params.at("key").as_string();
	if (!ai_hub::is_publication_key(key)) throw invalid("invalid_publication_key");
	const std::optional<ai_hub::KnowledgeArticle> article = ai_hub::read_knowledge_article(params);
	if (!article) throw invalid("invalid_article");
	const ai_hub::ImportedArticle imported = database.with([&](db::Database& db) { return ai_hub::import_knowledge(db, key, *article); });
	return Json::object({ { "id", imported.id }, { "created", imported.is_new } });
}

}

std::vector<celeritas::Operation> writing_operations(const WritingDeps& deps, const HasScope& has_scope) {
	db::SharedDatabase& database = deps.database;
	tabula::TextNotes& notes = deps.notes;
	std::vector<celeritas::Operation> out;
	const auto add = [&](SingleCall call) { out.push_back(single_call(std::move(call), has_scope, deps.log)); };
	const auto add_quick = [&](OperationNumber number, const char* scope, std::vector<std::string> fields, Json (*answer)(db::SharedDatabase&, const Json&)) {
		add({ .number = number, .scope = scope, .fields = std::move(fields), .at_once = kQuickAtOnce, .answer = [&database, answer](const Json& params, const std::string&) { return answer(database, params); } });
	};
	add_quick(OperationNumber::diary_section_read, "diary:read", { "date", "source" }, read_section);
	add_quick(OperationNumber::diary_section_put, "diary:write", { "date", "source", "title", "markdown" }, put_section);
	add_quick(OperationNumber::ai_article_import, "article:write", { "key", "title", "body_md", "source_url" }, import_article);
	add({
		.number = OperationNumber::note_import_text, .scope = "note:write", .fields = { "external_id", "title", "markdown", "source" }, .at_once = kNotesAtOnce,
		.answer = [&notes](const Json& params, const std::string&) { return import_note(notes, params); },
	});
	return out;
}

}
