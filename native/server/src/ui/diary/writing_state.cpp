// Domain: web-frontend
#include "ui/diary/writing_state.hpp"

#include "ui/address.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

WritingQueue WritingQueue::read(const Visit& visit) {
	WritingQueue out;
	const Json queues = visit.get("/api/queue/items");
	for (const auto& [name, queue] : queues.members()) {
		for (const Json& job : queue.at("items").items()) {
			const std::string& kind = job.at("kind").as_string();
			if (kind == "weekly") out.weeks.insert(job.at("weekStart").as_string());
			else if (kind.starts_with("diary")) out.days.insert(job.at("date").as_string());
		}
	}
	return out;
}

WritingState WritingState::of(const std::set<std::string>& queued, const Json& entry, const std::string& date) {
	const std::string& status = entry.at("status").as_string();
	const bool is_written = status == "done" || status == "error";
	return { .status = is_written ? status : "absent", .is_writing = queued.contains(date) };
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
