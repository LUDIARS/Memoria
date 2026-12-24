// Domain: hub-ai-article-sharing
#pragma once
//自動で書いた記事を外の Notion へ写してよいかを調べる (server/ai-hub/notion-transfer-*.ts と scripts/check-ai-note-notion-transfer.ts)。
//調べるだけで、どこへも送らない
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <portus/json.hpp>

#include "db/schema/schema.hpp"
#include "outbound_check/project_mentions.hpp"

namespace memoria::server::outbound_check {

struct Note {
	std::int64_t id = 0;
	std::string title;
	std::string body;
	std::optional<std::string> source_refs;
};

enum class Check { forbidden_term, project, sensitive_content, adult_content };
[[nodiscard]] std::string_view name_of(Check check);

struct TransferFinding {
	Check check;
	Finding finding;
};

enum class Disposition {
	transferable,
	generalization_required,	//案件や環境の話を一般の話に書き直せば写せる
	blocked,
};
[[nodiscard]] std::string_view name_of(Disposition disposition);

struct NoteCheck {
	std::int64_t id = 0;
	std::string title;
	Disposition disposition = Disposition::blocked;
	std::vector<TransferFinding> findings;
};

[[nodiscard]] NoteCheck check_note(const Note& note, const std::vector<std::string>& forbidden_terms, const ProjectNames& projects);

//結果のまとめ。題名が規則に当たった記事は、題名を伏せる
[[nodiscard]] portus::Json transfer_report(const std::vector<NoteCheck>& checks, std::size_t forbidden_term_count);
[[nodiscard]] std::string show_transfer_report(const portus::Json& report);

struct AllNotesCheck {
	portus::Json report;
	std::size_t forbidden_term_count = 0;
};
//DB にある記事の全部を調べる。要る表が無ければ std::runtime_error
[[nodiscard]] AllNotesCheck check_all_notes(db::Database& db);

}
