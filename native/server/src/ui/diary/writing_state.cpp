#include "ui/diary/writing_state.hpp"

#include "ui/address.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

bool is_queued(const Visit& visit, std::string_view key, const std::string& date) {
	const Json queues = visit.get("/api/queue/items");
	for (const auto& [name, queue] : queues.members()) {
		for (const Json& job : queue.at("items").items()) {
			const std::string& kind = job.at("kind").as_string();
			if ((kind.starts_with("diary") || kind == "weekly") && job.at(key) == Json(date)) return true;
		}
	}
	return false;
}

}

WritingState WritingState::of(const Visit& visit, const Json& entry, std::string_view key, const std::string& date) {
	const std::string& status = entry.at("status").as_string();
	return { .status = status.empty() ? "absent" : status, .is_writing = status == "pending" || is_queued(visit, key, date) };
}

Html WritingState::badge() const {
	if (is_writing) return ui::badge("生成中…", "busy");
	if (status == "done") return ui::badge("完了", "good");
	return status == "error" ? ui::badge("エラー", "bad") : ui::badge("未作成");
}

Html WritingState::make_button(const std::string& action, std::string_view part) const {
	return html(R"(<form class="inline" method="post" action="{}" data-part="{}"><button data-while="投入中…" {}>{}</button></form>)", Link(action), part, disabled(is_writing), status == "absent" ? "作成" : "再生成");
}

}
