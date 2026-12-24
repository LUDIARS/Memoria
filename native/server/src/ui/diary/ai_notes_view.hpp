// Domain: web-frontend
#pragma once
//さかのぼって AI ノート (AI タブの記事) を作る画面: 日記のある日を並べ、1 日ずつ作る
#include <string>

#include "ui/visit.hpp"

namespace memoria::server::ui::diary_screen {

inline constexpr const char* kAiNotesPath = "/ui/diary/ai-notes";

struct NoteRange {
	std::string from;
	std::string to;
	bool has_made_days = false;		//もう記事のある日も並べる
};

[[nodiscard]] Html ai_notes_view(const Visit& visit, const NoteRange& range);

}
