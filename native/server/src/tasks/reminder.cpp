// Domain: task-management
#include "tasks/reminder.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <exception>
#include <utility>

#include <portus/util.hpp>

#include "js/coerce.hpp"
#include "js/date_parse.hpp"
#include "js/local_time.hpp"
#include "js/text.hpp"
#include "net/known_service.hpp"
#include "settings/privacy.hpp"
#include "settings/store.hpp"

namespace memoria::server::tasks {

using portus::Json;

namespace {

constexpr const char* kTitle = "📋 本日のタスクリマインド";
constexpr const char* kLastSentKey = "tasks.reminder.last_sent_date";
constexpr double kTasksPerStatus = 20;
constexpr std::size_t kShownTasks = 5;
constexpr std::size_t kShownTitleUnits = 50;
constexpr std::size_t kDateLength = 10;

}

std::string reminder_text(const std::vector<Json>& tasks) {
	const auto count_of = [&](const char* status) {
		return std::to_string(std::ranges::count_if(tasks, [&](const Json& task) { return task.at("status").as_string() == status; }));
	};
	std::string text = "todo: " + count_of("todo") + " 件, 進行中: " + count_of("doing") + " 件\n";
	for (std::size_t i = 0; i < std::min(kShownTasks, tasks.size()); ++i) {
		text += (i > 0 ? "\n・" : "・") + js::slice_units(tasks[i].at("title").as_string(), kShownTitleUnits);
	}
	if (tasks.size() > kShownTasks) text += "\n…他 " + std::to_string(tasks.size() - kShownTasks) + " 件";
	return text;
}

Reminder::Reminder(ReminderDeps deps)
	: deps_(std::move(deps)), task_("task reminder", [this] { run_at(portus::now_ms()); }, deps_.log) {}

void Reminder::start() {
	task_.schedule({ .first_delay = std::chrono::minutes(1), .interval = std::chrono::minutes(1) });
}

void Reminder::run_at(std::int64_t now_ms) {
	const settings::Values values = deps_.database.with(settings::load);
	const Json privacy = settings::privacy_view(values);
	if (!js::truthy(privacy.at("tasks_reminder_enabled"))) return;
	const js::LocalTime now = js::local_time(now_ms);
	if (privacy.at("tasks_reminder_hour").as_number(-1) != now.hour || privacy.at("tasks_reminder_minute").as_number(-1) != now.minute) return;
	const std::string today = js::iso_string(static_cast<double>(now_ms)).substr(0, kDateLength);
	if (values.find(kLastSentKey) == today) return;

	const std::vector<Json> tasks = deps_.tasks.unfinished(kTasksPerStatus);
	if (!tasks.empty()) {
		const bool uses_nuntius = js::truthy(privacy.at("tasks_reminder_nuntius_enabled"));
		send(reminder_text(tasks), uses_nuntius ? privacy.at("tasks_reminder_nuntius_url").as_string() : "");
		deps_.log.info("[reminder] sent for " + today + ": " + std::to_string(tasks.size()) + " task(s)");
	}
	deps_.database.with([&](db::Database& db) { settings::save(db, { { kLastSentKey, today } }); });
}

void Reminder::send(const std::string& text, const std::string& nuntius_url) const {
	deps_.notify({ .title = kTitle, .body = text, .tag = "", .url = "" });
	if (nuntius_url.empty()) return;
	try {
		(void)net::call_service({ .url = nuntius_url, .headers = {}, .body = Json::object({ { "title", kTitle }, { "body", text } }) }, deps_.stop);
	} catch (const std::exception& error) {
		deps_.log.error(std::string("[reminder] nuntius failed: ") + error.what());
	}
}

}
