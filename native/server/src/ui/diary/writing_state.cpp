// Domain: web-frontend
#include "ui/diary/writing_state.hpp"

#include "ui/address.hpp"
#include "ui/parts.hpp"

namespace memoria::server::ui::diary_screen {

using portus::Json;

namespace {

constexpr const char* kRefreshSeconds = "3";

}

WritingQueue WritingQueue::read(const Visit& visit) {
	WritingQueue out;
	const Json queues = visit.get("/api/queue/items");
	for (const auto& [name, queue] : queues.members()) {
		for (const Json& job : queue.at("items").items()) {
			const std::string& kind = job.at("kind").as_string();
			if (kind == "weekly") out.weeks.emplace(job.at("weekStart").as_string(), "");
			else if (kind.starts_with("diary")) out.days.emplace(job.at("date").as_string(), "");
		}
	}
	for (auto& [date, chain] : out.days) chain = running_chain(visit, "diary-day", date);
	for (auto& [monday, chain] : out.weeks) chain = running_chain(visit, "weekly-report", monday);
	return out;
}

Following follow_all(const Writings& writings, std::string_view seconds) {
	if (writings.empty()) return {};
	Following out{ .seconds = std::string(seconds) };
	for (const auto& [date, chain] : writings) {
		if (!chain.empty()) out.chains += (out.chains.empty() ? "" : " ") + chain;
	}
	return out;
}

WritingState WritingState::of(const Writings& writings, const Json& entry, const std::string& date) {
	const std::string& status = entry.at("status").as_string();
	const bool is_written = status == "done" || status == "error";
	const auto writing = writings.find(date);
	if (writing == writings.end()) return { .status = is_written ? status : "absent" };
	return { .status = is_written ? status : "absent", .is_writing = true, .writing = { .seconds = kRefreshSeconds, .chains = writing->second } };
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
