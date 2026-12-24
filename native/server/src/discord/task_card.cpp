// Domain: discord-integration
#include "discord/task_card.hpp"

#include <cstdio>
#include <optional>
#include <string_view>

#include <portus/text.hpp>

#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "js/text.hpp"

namespace memoria::server::discord {

namespace {

constexpr std::size_t kMaxTitleUnits = 120;
constexpr std::size_t kMaxDetailsUnits = 200;

//"買い物, memo,仕事" → "買い物, 仕事"。memo は、期日を付けないという印なので見せない
std::string shown_categories(std::string_view written) {
	std::string shown;
	while (!written.empty()) {
		const std::size_t comma = written.find(',');
		const std::string_view name = portus::ecma_trim(written.substr(0, comma));
		written.remove_prefix(comma == std::string_view::npos ? written.size() : comma + 1);
		if (name.empty() || name == "memo") continue;
		if (!shown.empty()) shown += ", ";
		shown += name;
	}
	return shown;
}

//読めない期日は書かない
std::string due_line(const portus::Json& due_at, std::int64_t now_ms) {
	const std::optional<std::int64_t> due = js::parse_date(due_at.as_string());
	if (!due) return "";
	const js::LocalTime at = js::local_time(*due);
	char label[32];
	(void)std::snprintf(label, sizeof label, "%02d/%02d %02d:%02d", at.month, at.day, at.hour, at.minute);
	const std::string due_date = js::local_date(*due);
	const std::string today = js::local_date(now_ms);
	return (due_date == today ? "🟡 今日 " : *due < now_ms ? "🔴 期限超過 " : "期限 ") + std::string(label);
}

}

std::string task_card(const NewTask& task, std::int64_t now_ms) {
	std::string text = "📝 **タスク登録**: " + js::slice_units(task.title, kMaxTitleUnits);
	if (const std::string categories = shown_categories(task.category.as_string()); !categories.empty()) text += "\nカテゴリ: " + categories;
	if (const std::string due = due_line(task.due_at, now_ms); !due.empty()) text += "\n" + due;
	if (const std::string_view details = portus::ecma_trim(task.details); !details.empty()) text += "\n詳細: " + js::slice_units(details, kMaxDetailsUnits);
	return text;
}

}
