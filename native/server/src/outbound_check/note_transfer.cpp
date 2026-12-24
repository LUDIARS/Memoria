// Domain: hub-ai-article-sharing
#include "outbound_check/note_transfer.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "outbound_check/adult_content.hpp"
#include "outbound_check/forbidden_terms.hpp"
#include "outbound_check/sensitive_content.hpp"

namespace memoria::server::outbound_check {

using portus::Json;

namespace {

//禁止する語そのものも秘密になり得るので、どの語に当たったかは結果に出さない
constexpr std::string_view kForbiddenTermRule = "configured-forbidden-term";
constexpr const char* kTitleField = "title";
constexpr const char* kHiddenTitle = "[redacted: title matched a safety rule]";

//書き直せば写せるもの
bool is_generalizable(const TransferFinding& one) {
	if (one.check == Check::project) return one.finding.rule != rules::kUnreadableSource;
	constexpr std::string_view kEnvironmentRules[] = {
		rules::kLocalUserPath, rules::kLocalWorkspacePath, rules::kAbsoluteLocalPath, rules::kEnvironmentConfiguration, rules::kLocalRuntimeEndpoint, rules::kPersonalEnvironment,
	};
	return one.check == Check::sensitive_content && std::ranges::find(kEnvironmentRules, one.finding.rule) != std::ranges::end(kEnvironmentRules);
}

Disposition disposition_of(const std::vector<TransferFinding>& findings) {
	if (findings.empty()) return Disposition::transferable;
	return std::ranges::all_of(findings, is_generalizable) ? Disposition::generalization_required : Disposition::blocked;
}

void append(std::vector<TransferFinding>& all, Check check, std::vector<Finding> found) {
	for (Finding& one : found) all.push_back({ check, std::move(one) });
}

Json reasons_of(const NoteCheck& note) {
	Json out = Json::array();
	for (const TransferFinding& one : note.findings) {
		const Json reason = std::string(name_of(one.check)) + ":" + std::string(one.finding.rule);
		if (std::ranges::find(out.items(), reason) == out.items().end()) out.push_back(reason);
	}
	return out;
}

Json notes_with(const std::vector<NoteCheck>& checks, Disposition disposition) {
	Json out = Json::array();
	for (const NoteCheck& note : checks) {
		if (note.disposition != disposition) continue;
		const bool has_unsafe_title = std::ranges::any_of(note.findings, [](const TransferFinding& one) { return one.finding.field == kTitleField; });
		out.push_back(Json::object({ { "id", note.id }, { "title", has_unsafe_title ? kHiddenTitle : note.title }, { "reasons", reasons_of(note) } }));
	}
	return out;
}

std::size_t count_with(const std::vector<NoteCheck>& checks, Check check) {
	return static_cast<std::size_t>(std::ranges::count_if(checks, [check](const NoteCheck& note) {
		return std::ranges::any_of(note.findings, [check](const TransferFinding& one) { return one.check == check; });
	}));
}

std::string note_lines(const Json& notes) {
	std::string out;
	for (const Json& note : notes.items()) {
		std::string reasons;
		for (const Json& reason : note.at("reasons").items()) reasons += (reasons.empty() ? "" : ", ") + reason.as_string();
		out += "- [" + note.at("id").dump() + "] " + note.at("title").as_string() + " (" + reasons + ")\n";
	}
	return out;
}

void require_table(db::Database& db, const std::string& table) {
	auto statement = db.prepare("SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = ?");
	statement.bind(1, table);
	if (!statement.step()) throw std::runtime_error("required table is missing: " + table);
}

std::vector<Note> load_notes(db::Database& db) {
	std::vector<Note> notes;
	auto row = db.prepare("SELECT id, title, body_md, source_refs FROM ai_articles ORDER BY id");
	while (row.step()) {
		notes.push_back({ row.column_int64(0), row.column_text(1), row.column_text(2), row.column_is_null(3) ? std::nullopt : std::optional(row.column_text(3)) });
	}
	return notes;
}

std::vector<std::string> load_forbidden_terms(db::Database& db) {
	std::vector<std::string> terms;
	auto row = db.prepare("SELECT term FROM achievement_redaction_terms ORDER BY term");
	while (row.step()) terms.push_back(row.column_text(0));
	return terms;
}

}

std::string_view name_of(Check check) {
	switch (check) {
	case Check::forbidden_term: return "redaction";
	case Check::project: return "project-confidentiality";
	case Check::sensitive_content: return "sensitive-content";
	case Check::adult_content: break;
	}
	return "r18";
}

std::string_view name_of(Disposition disposition) {
	switch (disposition) {
	case Disposition::transferable: return "transferable";
	case Disposition::generalization_required: return "generalization-required";
	case Disposition::blocked: break;
	}
	return "blocked";
}

NoteCheck check_note(const Note& note, const std::vector<std::string>& forbidden_terms, const ProjectNames& projects) {
	const Fields fields{ { kTitleField, note.title }, { "body_md", note.body } };
	NoteCheck out{ note.id, note.title, Disposition::blocked, {} };
	for (const TermFinding& found : find_forbidden_terms(fields, forbidden_terms)) out.findings.push_back({ Check::forbidden_term, { found.field, kForbiddenTermRule, found.index } });
	append(out.findings, Check::project, find_project_material(fields, note.source_refs, projects));
	append(out.findings, Check::sensitive_content, find_sensitive_content(fields));
	append(out.findings, Check::adult_content, find_adult_content(fields));
	out.disposition = disposition_of(out.findings);
	return out;
}

Json transfer_report(const std::vector<NoteCheck>& checks, std::size_t forbidden_term_count) {
	const Json candidates = notes_with(checks, Disposition::generalization_required);
	const Json blocked = notes_with(checks, Disposition::blocked);
	return Json::object({
		{ "total", checks.size() },
		{ "transferable", std::ranges::count(checks, Disposition::transferable, &NoteCheck::disposition) },
		{ "generalizationRequired", candidates.items().size() },
		{ "blocked", blocked.items().size() },
		{ "checks", Json::object({
			{ "configuredRedactionTerms", forbidden_term_count },
			{ "redactionBlocked", count_with(checks, Check::forbidden_term) },
			{ "projectConfidentialityFlagged", count_with(checks, Check::project) },
			{ "sensitiveContentFlagged", count_with(checks, Check::sensitive_content) },
			{ "r18Blocked", count_with(checks, Check::adult_content) },
		}) },
		{ "generalizationCandidates", candidates },
		{ "blockedArticles", blocked },
	});
}

std::string show_transfer_report(const Json& report) {
	const Json& counts = report.at("checks");
	const auto line = [](const char* label, const Json& count) { return std::string(label) + ": " + count.dump() + "\n"; };
	return line("Checked", report.at("total")) + line("Transferable", report.at("transferable")) + line("Generalization required", report.at("generalizationRequired"))
		+ line("Blocked", report.at("blocked")) + line("Configured redaction terms", counts.at("configuredRedactionTerms")) + line("Redaction blocked", counts.at("redactionBlocked"))
		+ line("Project confidentiality flagged", counts.at("projectConfidentialityFlagged")) + line("Sensitive content flagged", counts.at("sensitiveContentFlagged"))
		+ line("R18 blocked", counts.at("r18Blocked"))
		+ "Generalization candidates:\n" + note_lines(report.at("generalizationCandidates")) + "Blocked articles:\n" + note_lines(report.at("blockedArticles"));
}

AllNotesCheck check_all_notes(db::Database& db) {
	require_table(db, "ai_articles");
	require_table(db, "achievement_redaction_terms");
	const std::vector<Note> notes = load_notes(db);
	const std::vector<std::string> terms = load_forbidden_terms(db);
	ProjectNames projects;
	for (const Note& note : notes) {
		if (note.source_refs) projects.collect(*note.source_refs);
	}
	std::vector<NoteCheck> checks;
	for (const Note& note : notes) checks.push_back(check_note(note, terms, projects));
	return { transfer_report(checks, terms.size()), terms.size() };
}

}
